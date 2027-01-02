// Boarding flow: moves the captain from the helm to the first-person deck fight and back.
#include "RSGGameMode.h"
#include "RSGGameInstance.h"
#include "RSGCaptainShip.h"
#include "RSGPirateSkiff.h"
#include "RSGPlayerController.h"
#include "RSGDeckFight.h"
#include "RSGFx.h"
#include "RSGWaveTable.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Engine/DirectionalLight.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerInput.h"
#include "Engine/SkyLight.h"
#include "Components/SkyLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "InputCoreTypes.h"

namespace
{
	constexpr float WarnTime = 3.0f;
	constexpr float LeaveTime = 0.7f;
	constexpr int32 NumDeckShots = 6;
	const TCHAR* DeckShotNames[NumDeckShots] = { TEXT("11-deck-firefight"), TEXT("12-deck-boarding"), TEXT("13-deck-crew"), TEXT("14-deck-aim"), TEXT("15-deck-shotgun"), TEXT("16-deck-secured") };

	ARSGPlayerController* DeckPC(const UObject* Ctx) { return Cast<ARSGPlayerController>(UGameplayStatics::GetPlayerController(Ctx, 0)); }

	// A higher sun keeps the lanes between containers readable. Azimuth is unchanged to match the ocean shader.
	void SetDeckSun(UWorld* World, bool bDeck)
	{
		FVector ToSun(RSGSunDir[0], RSGSunDir[1], RSGSunDir[2]);
		if (bDeck)
		{
			const FVector Flat = FVector(ToSun.X, ToSun.Y, 0.0).GetSafeNormal();
			const float El = FMath::DegreesToRadians(56.f);
			ToSun = Flat * FMath::Cos(El) + FVector(0, 0, FMath::Sin(El));
		}
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			It->SetActorRotation((-ToSun).Rotation());
			// the sun stays the primary light while the deck fill lights are active
			if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(It->GetLightComponent())) L->SetForwardShadingPriority(10);
		}
		for (TActorIterator<ASkyLight> It(World); It; ++It)
			if (USkyLightComponent* Sky = It->GetLightComponent()) Sky->SetIntensity(bDeck ? 3.0f : 1.6f);
	}

	void TestKey(APlayerController* PC, const FKey& Key, bool bDown)
	{
		if (!PC->PlayerInput) return;
		PRAGMA_DISABLE_DEPRECATION_WARNINGS
		PC->PlayerInput->InputKey(FInputKeyParams(Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.0 : 0.0));
		PRAGMA_ENABLE_DEPRECATION_WARNINGS
	}

	void TestAxis(APlayerController* PC, const FKey& Key, double Delta, float Dt)
	{
		if (!PC->PlayerInput) return;
		PRAGMA_DISABLE_DEPRECATION_WARNINGS
		PC->PlayerInput->InputKey(FInputKeyParams(Key, Delta, Dt, 1));
		PRAGMA_ENABLE_DEPRECATION_WARNINGS
	}

	FActorSpawnParameters AlwaysSpawn()
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return P;
	}
}

void ARSGGameMode::SpawnBoarder()
{
	if (!PlayerShip) return;
	bBoarderSent = true;
	const float Side = FMath::RandBool() ? 1.f : -1.f;
	const FRotator Yaw(0.f, PlayerShip->GetActorRotation().Yaw, 0.f);
	const FVector Loc = PlayerShip->GetActorLocation() + Yaw.RotateVector(FVector(-5200.f, Side * 2600.f, 0.f)) + FVector(0, 0, 40);
	ARSGPirateSkiff* K = GetWorld()->SpawnActor<ARSGPirateSkiff>(Loc, Yaw, AlwaysSpawn());
	if (!K) return;
	// tough enough to survive the approach unless the captain focuses fire on it
	const float Dps = PlayerShip->Stats.TurretFireRate * PlayerShip->Stats.TurretDamage + PlayerShip->SecurityLevel * 10.f;
	K->ConfigureAI(Dps * (5.5f + 0.5f * ActiveContract.ThreatLevel), 0.f, 99.f);
	K->MaxSpeed = FMath::Max(2600.f, PlayerShip->MaxSpeed + 700.f);
	K->TurnRate = 90.f;
	K->Accel = 1400.f;
	K->Speed = K->MaxSpeed * 0.8f;
	K->bBoarder = true;
	K->LatchSide = Side;
	K->LatchX = FMath::FRandRange(-900.f, 300.f);
	K->SetTargetShip(PlayerShip);
	EnemySkiffs.Add(K);
	Callout = FString::Printf(TEXT("BOARDING PARTY TO %s - STOP THAT SKIFF!"), Side > 0 ? TEXT("STARBOARD") : TEXT("PORT"));
	CalloutTime = 4.5f;
}

void ARSGGameMode::SetVesselParked(ARSGVesselPawn* V, bool bParked)
{
	if (!IsValid(V)) return;
	if (bParked)
	{
		if (V->IsHidden()) return;
		ParkedVessels.Add(V);
	}
	V->SetActorHiddenInGame(bParked);
	V->SetActorTickEnabled(!bParked);
	V->SetActorEnableCollision(!bParked);
}

void ARSGGameMode::BeginBoarding()
{
	if (!PlayerShip || DeckPhase != 0) return;
	DeckPhase = 1;
	DeckClock = 0.f;
	bDrill = false;
	DeckResult = 0;
	SavedHealth = PlayerShip->Health;
	PlayerShip->StopFire();
	PlayerShip->bScripted = true;
	PlayerShip->Steer = 0.f;
	PlayerShip->ThrottleInput = 0.f;
	PlayerShip->DamageReduction = 0.8f;
	Callout = TEXT("PIRATES ABOARD! GET ON DECK!");
	CalloutTime = WarnTime;
	UE_LOG(LogTemp, Display, TEXT("RSGDeck boarding started"));
}

void ARSGGameMode::StartDrill()
{
	URSGGameInstance* Inst = GI();
	if (!Inst || DeckPhase != 0) return;
	if (!bDeckAssets) { Inst->StatusLine = TEXT("Deck assets missing. Run Scripts\\DeployGfx.ps1 -Deck"); return; }
	ClearMissionActors();
	if (PlayerShip) { PlayerShip->Destroy(); PlayerShip = nullptr; }
	bShowcaseSpawned = false;
	ActiveContract = Inst->CurrentContract();
	CalloutTime = 0.f;
	bDrill = true;
	DeckResult = 0;
	Inst->Flow = ERSGFlow::Mission;
	EnterDeck();
}

void ARSGGameMode::EnterDeck()
{
	URSGGameInstance* Inst = GI();
	ARSGPlayerController* PC = DeckPC(this);
	if (!Inst || !PC) return;

	Deck::Config Cfg;
	Cfg.Threat = FMath::Clamp(ActiveContract.ThreatLevel, 1, 4);
	Cfg.Security = RSG::UpgradeLevel(Inst->Career, TEXT("securityTeam"));
	Cfg.Kit = Cfg.Armor = FMath::Clamp(RSG::UpgradeLevel(Inst->Career, TEXT("deckKit")), 0, 3);
	const int32 Wire = RSG::UpgradeLevel(Inst->Career, TEXT("barbedWire"));
	Cfg.Boarders = FMath::Max(6, 6 + Cfg.Threat * 2 + Cfg.Security - Wire);
	Cfg.Seed = (uint32)FMath::Rand() + 1u;
	if (Inst->bDeckTest) { Cfg.God = true; Cfg.Seed = 7; }

	FVector At(0, 0, Deck::Freeboard);
	if (PlayerShip && !bDrill)
	{
		At.X = PlayerShip->GetActorLocation().X;
		At.Y = PlayerShip->GetActorLocation().Y;
		PlayerShip->Health = FMath::Max(SavedHealth, 1.f);
		PlayerShip->bDead = false;
		PlayerShip->DamageReduction = PlayerShip->Stats.DamageReduction;
	}
	for (TActorIterator<ARSGVesselPawn> It(GetWorld()); It; ++It) SetVesselParked(*It, true);
	if (ARSGFx* Fx = ARSGFx::Get(GetWorld())) Fx->ClearAll();
	SetDeckSun(GetWorld(), true);

	// pirate skiffs waiting under the ladders
	const FVector Moor[3] = { FVector(-600, 1350, 0), FVector(400, -1350, 0), FVector(1950, 1350, 0) };
	for (const FVector& M : Moor)
	{
		if (ARSGPirateSkiff* K = GetWorld()->SpawnActor<ARSGPirateSkiff>(FVector(At.X + M.X, At.Y + M.Y, 0.0), FRotator::ZeroRotator, AlwaysSpawn()))
		{
			K->ConfigureAI(100.f, 0.f, 99.f);
			K->bMoored = true;
			K->Throttle = 0.f;
			K->SetActorEnableCollision(false);
			MooredSkiffs.Add(K);
		}
	}

	DeckFight = GetWorld()->SpawnActor<ARSGDeckFight>(At, FRotator::ZeroRotator, AlwaysSpawn());
	if (!DeckFight) { LeaveDeck(); return; }
	DeckFight->bDrill = bDrill;
	DeckFight->Sensitivity = DeckSensitivity;
	DeckFight->Begin(Cfg);
	PC->Possess(DeckFight);
	PC->SetViewTarget(DeckFight);
	PC->SetDeckInput(true);
	DeckPhase = 2;
	DeckClock = 0.f;
	DeckFade = 1.f;
	++DeckFights;
	CalloutTime = 0.f;
	UE_LOG(LogTemp, Display, TEXT("RSGDeck fight started: %d boarders, %d guards, missing %d, sounds %d"), Cfg.Boarders, Cfg.Security, DeckFight->MissingAssets, DeckFight->SoundsLoaded);
}

void ARSGGameMode::AbandonDeck()
{
	if (!DeckFight || DeckPhase != 2) return;
	if (GI() && GI()->Flow == ERSGFlow::Paused) TogglePause();
	if (!DeckFight->Sim.Result) DeckFight->Sim.StageEnd(2);
	DeckFight->Sim.EndT = 10.f;
}

void ARSGGameMode::TickDeck(float Dt)
{
	DeckClock += Dt;
	if (DeckPhase == 0) { DeckFade = FMath::Max(0.f, DeckFade - Dt * 1.5f); return; }
	if (DeckPhase == 1)
	{
		if (PlayerShip) { PlayerShip->Health = FMath::Max(PlayerShip->Health, SavedHealth); PlayerShip->bDead = false; }
		DeckFade = FMath::Clamp((DeckClock - (WarnTime - 0.7f)) / 0.7f, 0.f, 1.f);
		if (DeckClock >= WarnTime) EnterDeck();
		return;
	}
	if (DeckPhase == 2)
	{
		DeckFade = FMath::Max(0.f, 1.f - DeckClock / 0.9f);
		if (!DeckFight) { LeaveDeck(); return; }
		const Deck::Sim& S = DeckFight->Sim;
		if (S.Result)
		{
			DeckFight->Bonus = (S.Result == 1 && !bDrill) ? S.CrewLeft() * (ActiveContract.BasePayout / 20) : 0;
			if (S.EndT > (S.Result == 1 ? 5.5f : 4.5f) && !DeckFight->bFrozen)
			{
				DeckResult = S.Result;
				if (GI()) GI()->DeckBonus += DeckFight->Bonus;
				DeckSummary = FString::Printf(TEXT("%d boarders stopped, %d/%d crew saved"), (int32)S.Kills, (int32)S.CrewLeft(), (int32)Deck::NumCrew);
				DeckPhase = 3;
				DeckClock = 0.f;
			}
		}
		return;
	}
	DeckFade = FMath::Clamp(DeckClock / LeaveTime, 0.f, 1.f);
	if (DeckClock >= LeaveTime) LeaveDeck();
}

void ARSGGameMode::ClearDeck()
{
	if (DeckFight)
	{
		DeckSensitivity = DeckFight->Sensitivity;
		DeckFight->Destroy();
		DeckFight = nullptr;
		SetDeckSun(GetWorld(), false);
		if (ARSGFx* Fx = ARSGFx::Get(GetWorld())) Fx->ClearAll();
		if (ARSGPlayerController* PC = DeckPC(this)) PC->SetDeckInput(false);
	}
	for (ARSGPirateSkiff* K : MooredSkiffs) if (IsValid(K)) K->Destroy();
	MooredSkiffs.Reset();
	for (const TWeakObjectPtr<ARSGVesselPawn>& V : ParkedVessels) if (V.IsValid()) SetVesselParked(V.Get(), false);
	ParkedVessels.Reset();
	DeckPhase = 0;
	DeckClock = 0.f;
}

void ARSGGameMode::LeaveDeck()
{
	URSGGameInstance* Inst = GI();
	const bool bWasDrill = bDrill;
	ClearDeck();
	bDrill = false;
	DeckFade = 1.f;
	UE_LOG(LogTemp, Display, TEXT("RSGDeck fight over: result %d (%s)"), DeckResult, *DeckSummary);
	if (!Inst) return;

	if (bWasDrill || !PlayerShip)
	{
		DeckFade = 0.f;
		Inst->bVictory = DeckResult == 1;
		Inst->LastPayout = 0;
		Inst->ResultNote.Empty();
		Inst->ResultText = FString::Printf(TEXT("DRILL %s  %s"), DeckResult == 1 ? TEXT("PASSED") : TEXT("FAILED"), *DeckSummary);
		Inst->Flow = ERSGFlow::Result;
		SpawnShowcase();
		return;
	}

	ARSGCaptainShip* Ship = PlayerShip;
	Ship->bBoarded = false;
	Ship->bCanBeBoarded = false; // one deck fight per voyage
	Ship->bScripted = false;
	Ship->BoardingThreat = 0.f;
	Ship->StopFire();
	if (ARSGPlayerController* PC = DeckPC(this))
	{
		PC->Possess(Ship);
		PC->SetViewTarget(Ship);
		PC->SetDeckInput(false);
	}
	if (DeckResult == 1)
	{
		// the boats that put men aboard are finished
		for (int32 I = EnemySkiffs.Num() - 1; I >= 0; --I)
		{
			ARSGPirateSkiff* K = EnemySkiffs[I];
			if (K && !K->bDead && (K->bBoarder || FVector::Dist2D(K->GetActorLocation(), Ship->GetActorLocation()) < 4000.f))
			{
				++Ship->SkiffsDefeated;
				K->Destroy();
				EnemySkiffs.RemoveAt(I);
			}
		}
		Callout = FString::Printf(TEXT("DECK SECURED - CREW BONUS $%d"), Inst->DeckBonus);
		CalloutTime = 4.f;
	}
	else
	{
		DeckFade = 0.f;
		Inst->CaptureShip(Ship->Health, DeckResult == 3 ? TEXT("Crew lost to boarders") : TEXT("Overrun by boarders"));
	}
}

// ---------------- automated play test (-RSGDeckTest) ----------------

void ARSGGameMode::DeckCheck(bool bOk, const TCHAR* What)
{
	if (!bOk) ++TestFails;
	UE_LOG(LogTemp, Display, TEXT("RSGDeckTest %s: %s"), bOk ? TEXT("ok") : TEXT("FAILED"), What);
}

void ARSGGameMode::DeckShot(const TCHAR* Name)
{
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Screenshots"));
	IFileManager::Get().MakeDirectory(*Dir, true);
	FScreenshotRequest::RequestScreenshot(Dir / FString(Name) + TEXT(".png"), true, false);
	UE_LOG(LogTemp, Display, TEXT("RSGDeckTest shot %s"), Name);
}

void ARSGGameMode::StageDeckShot(int32 Index)
{
	using Deck::V3;
	Deck::Config Cfg;
	Cfg.Threat = 2; Cfg.Boarders = 12; Cfg.Security = 2; Cfg.Seed = 3; Cfg.God = true;
	DeckFight->bFrozen = true;
	DeckFight->bAutoPilot = false;
	DeckFight->Restart(Cfg);
	if (ARSGFx* Fx = ARSGFx::Get(GetWorld())) Fx->ClearAll();
	Deck::Sim& S = DeckFight->Sim;
	S.Events.clear();
	S.Time = 20.f; S.Kills = 3; S.ToSpawn = 9; S.Shots = 40; S.Hits = 17; S.Heads = 1;
	S.Hp = 82.f; S.Armor = 20.f;
	auto Foe = [&S](int32 Look, float X, float Y, bool bCrouch, bool bRun) { const int32 I = S.Stage(Look, V3(X, Y, 0), 0.f, bCrouch, bRun); S.ToSpawn++; S.Actors[I].Anim = 0.2f; return I; };
	switch (Index)
	{
	case 0:
	{
		const int32 A = Foe(0, -1450, -240, false, false);
		S.Actors[A].Hp = 60;
		Foe(1, -1150, -350, false, true);
		Foe(2, -1250, 40, true, false);
		const int32 D = Foe(1, -1700, -130, false, false);
		S.Actors[D].S = Deck::Dead; S.Actors[D].Fall = 5;
		S.StageLook(V3(-2030, -260, 0), V3(-1450, -240, 130));
		S.Mag[0] = 21; S.HitT = 1; S.HurtT = 0.4f;
		Deck::HitMark M; M.Yaw = 40; M.T = 1.2f; S.Marks.push_back(M);
		DeckFight->Feed(TEXT("Boarder down  -  headshot"), FLinearColor(0.55f, 1.f, 0.65f));
		DeckFight->Feed(TEXT("Boarder climbing the starboard rail"), FLinearColor(1.f, 0.45f, 0.35f));
		break;
	}
	case 1:
		S.StageClimb(1, 2.25f); S.Actors.back().Look = 0;
		Foe(2, -860, 820, false, true);
		S.StageLook(V3(-1250, 840, 0), V3(-600, 1020, 130));
		DeckFight->Say(TEXT("BOARDING WAVE 2 OF 2"), 30.f);
		break;
	case 2:
		S.Damage(1, 500, S.Actors[1].Pos, false, false);
		S.Actors[1].Fall = 5; S.Actors[1].Bleed = 17;
		S.Actors[0].Hp = 55; S.Actors[0].Alert = 5;
		S.Events.clear();
		S.Cur = 2;
		S.StageLook(V3(-2330, -140, 0), V3(-2670, -420, 70));
		break;
	case 3:
		Foe(2, 1600, 290, false, false);
		S.Ads = 1;
		S.StageLook(V3(400, -400, 0), V3(1600, 290, 130));
		break;
	case 4:
		Foe(1, -680, 70, false, true);
		Foe(0, -580, -130, false, false);
		S.Cur = 1; S.Mag[1] = 5;
		S.StageLook(V3(-1000, 30, 0), V3(-650, 60, 135));
		break;
	default:
		S.Kills = 12; S.ToSpawn = 0; S.Time = 74.f;
		S.StageLook(V3(-1400, -820, 0), V3(-2800, -200, 380));
		S.StageEnd(1);
		S.EndT = 3.f;
		DeckFight->Bonus = 4800;
		break;
	}
	DeckFade = 0.f;
	DeckClock = 5.f;
	DeckFight->Refresh();
}

void ARSGGameMode::TickDeckTest(float Dt)
{
	URSGGameInstance* Inst = GI();
	ARSGPlayerController* PC = DeckPC(this);
	if (!Inst || !PC) return;
	TestClock += Dt;
	auto Next = [this](int32 Step) { TestStep = Step; TestClock = 0.f; bTestTaken = false; };
	auto Timeout = [&](float T, const TCHAR* What) { if (TestClock > T) { DeckCheck(false, What); Next(99); return true; } return false; };

	switch (TestStep)
	{
	case 0:
		if (TestClock < 1.f) return;
		DeckCheck(bDeckAssets, TEXT("deck assets present"));
		if (!bDeckAssets) { Next(99); return; }
		Inst->StartCareer(ERSGRole::Captain);
		Inst->Career.Upgrades.Add(TEXT("securityTeam"), 0);
		StartMission();
		NextWave = 2;
		SpawnWave(1);
		for (ARSGPirateSkiff* K : EnemySkiffs)
			if (K && K->bBoarder) K->SetActorLocation(PlayerShip->HullPoint(FVector(-1500, K->LatchSide * 1600, 0)));
		Next(1);
		break;
	case 1:
	{
		ARSGPirateSkiff* B = nullptr;
		for (ARSGPirateSkiff* K : EnemySkiffs) if (K && K->bBoarder) B = K;
		if (!B) { DeckCheck(false, TEXT("boarder spawned")); Next(99); return; }
		PlayerShip->Health = PlayerShip->MaxHealth;
		if (B->bLatched && PlayerShip->BoardingThreat > 50.f && !bTestTaken)
		{
			DeckCheck(true, TEXT("boarder latched and threat rising"));
			DeckShot(TEXT("10-boarding-skiff"));
			bTestTaken = true;
		}
		if (DeckPhase == 1) { DeckCheck(true, TEXT("boarding triggered")); Next(2); return; }
		Timeout(40.f, TEXT("boarding triggered in time"));
		break;
	}
	case 2:
		if (DeckPhase == 2 && DeckFight)
		{
			DeckCheck(PC->GetPawn() == DeckFight.Get(), TEXT("deck pawn possessed"));
			DeckCheck(!PC->bShowMouseCursor, TEXT("mouse captured"));
			DeckCheck(DeckFight->MissingAssets == 0, TEXT("all deck meshes loaded"));
			UE_LOG(LogTemp, Display, TEXT("RSGDeckTest sounds loaded: %d"), DeckFight->SoundsLoaded);
			TestShot = 0;
			StageDeckShot(0);
			Next(3);
			return;
		}
		Timeout(15.f, TEXT("entered deck"));
		break;
	case 3:
	{
		Deck::Sim& S = DeckFight->Sim;
		const float Settle = TestShot == 0 ? 14.f : 4.f;
		for (FRSGFeedLine& L : DeckFight->FeedLines) L.Time = 4.f;
		if (!bTestTaken)
		{
			TestFx -= Dt;
			if (TestFx <= 0.f && TestClock > Settle - 1.f)
			{
				TestFx = TestShot == 4 ? 0.45f : 0.2f;
				const int32 F = Deck::NumCrew + 2;
				if (TestShot == 0)
				{
					S.Shots = 40; S.Mag[0] = 22; S.Actors[F].Hp = 1000; S.StageFire(); S.Actors[F].Hp = 60; S.Mag[0] = 21; S.HitT = 1;
					S.StageEnemyFire(F + 2, S.Pos + Deck::V3(0, 200, 150));
					S.Kick = 0.3f;
				}
				if (TestShot == 4) { S.Mag[1] = 6; S.Actors[F].Hp = 1000; S.Actors[F + 1].Hp = 1000; S.StageFire(); S.Actors[F].Hp = S.Actors[F + 1].Hp = 100; S.Kick = 0.3f; S.KickP = 0; S.KickY = 0; S.Pitch = 0; }
				S.Bloom = 0.f;
				if (TestShot == 0) { S.KickP = 0; S.KickY = 0; S.StageLook(S.Pos, Deck::V3(-1450, -240, 130)); }
				if (TestShot == 4) S.StageLook(S.Pos, Deck::V3(-650, 60, 135));
				DeckFight->Refresh();
			}
			if (TestClock >= Settle) { DeckShot(DeckShotNames[TestShot]); bTestTaken = true; TestClock = 0.f; }
		}
		else if (TestClock > 1.f)
		{
			if (++TestShot < NumDeckShots) { StageDeckShot(TestShot); Next(3); return; }
			Deck::Config Cfg; Cfg.Threat = 1; Cfg.Boarders = 8; Cfg.Seed = 7; Cfg.God = true;
			DeckFight->Restart(Cfg);
			DeckFight->bFrozen = false;
			DeckFight->bAutoPilot = true;
			DeckFight->SimSpeed = 4.f;
			Next(4);
		}
		break;
	}
	case 4:
		if (DeckPhase == 0)
		{
			DeckCheck(DeckResult == 1, TEXT("autopilot cleared the deck"));
			DeckCheck(PlayerShip && PC->GetPawn() == PlayerShip.Get() && !PlayerShip->IsHidden(), TEXT("returned to the helm"));
			DeckCheck(Inst->DeckBonus > 0, TEXT("crew bonus awarded"));
			DeckCheck(Inst->Flow == ERSGFlow::Mission && PC->bShowMouseCursor, TEXT("voyage resumed"));
			if (PlayerShip) PlayerShip->DistanceTravelled = ActiveContract.Distance + 10.f;
			Next(5);
			return;
		}
		Timeout(150.f, TEXT("autopilot finished in time"));
		break;
	case 5:
		if (Inst->Flow == ERSGFlow::Result)
		{
			DeckCheck(Inst->bVictory && Inst->LastPayout > ActiveContract.BasePayout, TEXT("mission paid out with bonus"));
			ReturnToArmory();
			StartDrill();
			DeckCheck(DeckPhase == 2 && bDrill, TEXT("drill started"));
			TestInput = 0;
			Next(8);
			return;
		}
		Timeout(10.f, TEXT("mission completed"));
		break;
	case 8:
	{
		// drive the real keyboard and mouse path through the player input stack
		if (!DeckFight) { DeckCheck(false, TEXT("drill running for input test")); Next(99); return; }
		Deck::Sim& S = DeckFight->Sim;
		auto Step = [&]() { ++TestInput; TestClock = 0.f; };
		switch (TestInput)
		{
		case 0: if (TestClock > 0.5f) { TestMark = S.Pos.X; TestKey(PC, EKeys::W, true); Step(); } break;
		case 1: if (TestClock > 0.2f) { TestKey(PC, EKeys::W, false); DeckCheck(S.Pos.X > TestMark + 15.f, TEXT("input: W moves forward")); Step(); } break;
		case 2: TestMark = S.Yaw; TestAxis(PC, EKeys::MouseX, 200.0, Dt); Step(); break;
		case 3: if (TestClock > 0.2f) { DeckCheck(Deck::AngDiff(TestMark, S.Yaw) > 2.f, TEXT("input: mouse X turns right")); TestMark = S.Pitch; TestAxis(PC, EKeys::MouseY, 100.0, Dt); Step(); } break;
		case 4: if (TestClock > 0.2f) { DeckCheck(S.Pitch > TestMark + 1.f, TEXT("input: mouse up looks up")); TestKey(PC, EKeys::LeftMouseButton, true); TestKey(PC, EKeys::RightMouseButton, true); Step(); } break;
		case 5: if (TestClock > 0.4f)
			{
				TestKey(PC, EKeys::LeftMouseButton, false); TestKey(PC, EKeys::RightMouseButton, false);
				DeckCheck(S.Shots > 0, TEXT("input: left mouse fires"));
				DeckCheck(S.Ads > 0.5f, TEXT("input: right mouse aims"));
				Step();
			} break;
		case 6: if (TestClock > 0.2f) { TestKey(PC, EKeys::R, true); Step(); } break;
		case 7: if (TestClock > 0.2f) { TestKey(PC, EKeys::R, false); DeckCheck(S.ReloadT > 0.f, TEXT("input: R reloads")); TestKey(PC, EKeys::Two, true); Step(); } break;
		case 8: if (TestClock > 0.6f) { TestKey(PC, EKeys::Two, false); DeckCheck(S.Cur == 1, TEXT("input: 2 selects shotgun")); TestKey(PC, EKeys::One, true); Step(); } break;
		case 9: if (TestClock > 0.6f) { TestKey(PC, EKeys::One, false); DeckCheck(S.Cur == 0, TEXT("input: 1 selects carbine")); Next(6); } break;
		default: Next(6); break;
		}
		break;
	}
	case 6:
		if (TestClock > 1.f && DeckFight && DeckPhase == 2 && !bTestTaken)
		{
			bTestTaken = true;
			TogglePause();
			DeckCheck(Inst->Flow == ERSGFlow::Paused, TEXT("paused on deck"));
			AbandonDeck();
			DeckCheck(Inst->Flow == ERSGFlow::Mission, TEXT("unpaused to abandon"));
		}
		if (Inst->Flow == ERSGFlow::Result)
		{
			DeckCheck(!Inst->bVictory && !DeckFight && Inst->Career.MissionsFailed == 0, TEXT("drill ended without touching the career"));
			ReturnToArmory();
			StartMission();
			PlayerShip->bBoarded = true;
			Next(7);
			return;
		}
		Timeout(20.f, TEXT("drill ended"));
		break;
	case 7:
		if (DeckPhase == 2 && DeckFight && !bTestTaken) { bTestTaken = true; DeckFight->Sim.StageEnd(2); }
		if (Inst->Flow == ERSGFlow::Captured)
		{
			DeckCheck(!Inst->bVictory && Inst->Career.MissionsFailed == 1 && Inst->Career.bShipHeld, TEXT("losing on deck gets the ship captured"));
			ReturnToArmory();
			Next(99);
			return;
		}
		Timeout(25.f, TEXT("loss resolved"));
		break;
	default:
		if (!bTestTaken) { bTestTaken = true; UE_LOG(LogTemp, Display, TEXT("RSGDeckTest RESULT %s (%d failures)"), TestFails ? TEXT("FAIL") : TEXT("PASS"), TestFails); }
		if (TestClock > 1.5f) FPlatformMisc::RequestExit(false);
		break;
	}
}
