// Pirate prize run: after a capture the player takes the helm and brings the ship to an anchorage for ransom.
#include "RSGGameMode.h"
#include "RSGGameInstance.h"
#include "RSGCaptainShip.h"
#include "RSGPirateSkiff.h"
#include "RSGFx.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"

namespace
{
	FActorSpawnParameters PrizeSpawn()
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return P;
	}
}

float ARSGGameMode::PrizeDistance() const
{
	return PlayerShip ? (float)FVector::Dist2D(PlayerShip->GetActorLocation(), Anchorage) : 0.f;
}

float ARSGGameMode::PrizeCondition() const
{
	if (!bPrizeRun) return TargetShip ? FMath::Clamp(TargetShip->Health / FMath::Max(1.f, TargetShip->MaxHealth), 0.f, 1.f) : 0.f;
	if (!PlayerShip) return 0.f;
	// damage taken on the way home comes off the condition the ship was captured in
	const float Lost = (PrizeStartHealth - PlayerShip->Health) / FMath::Max(1.f, PlayerShip->MaxHealth);
	return FMath::Clamp(PrizeCaptureCondition - FMath::Max(0.f, Lost), 0.f, 1.f);
}

int32 ARSGGameMode::PrizeValue() const
{
	return RSG::PrizeRansom(ActiveContract.RansomPayout, PrizeCondition());
}

void ARSGGameMode::BeginPrizeRun()
{
	URSGGameInstance* Inst = GI();
	if (!Inst || !TargetShip || !PlayerSkiff) return;
	bPrizeRun = true;
	PrizeCaptureCondition = FMath::Clamp(TargetShip->Health / FMath::Max(1.f, TargetShip->MaxHealth), 0.f, 1.f);
	PrizeSkiffHealth = PlayerSkiff->Health;

	PlayerShip = TargetShip;
	TargetShip = nullptr;
	PlayerShip->MakePrize(Inst->Career);
	PrizeStartHealth = PlayerShip->Health;

	// the player's own skiff and any surviving wingmen fall in as escorts
	TArray<ARSGPirateSkiff*> Escorts;
	Escorts.Add(PlayerSkiff);
	for (ARSGPirateSkiff* K : EnemySkiffs) if (IsValid(K) && !K->bDead) Escorts.Add(K);
	for (ARSGPirateSkiff* K : EnemySkiffs) if (IsValid(K) && K->bDead) K->Destroy();
	EnemySkiffs.Reset();
	for (int32 I = 0; I < Escorts.Num(); ++I)
	{
		ARSGPirateSkiff* K = Escorts[I];
		const float Side = (I % 2 == 0) ? 1.f : -1.f;
		K->MakeEscort(PlayerShip, Side * (I < 2 ? 1400.f : 300.f), 5.f + 1.5f * RSG::UpgradeLevel(Inst->Career, TEXT("hmg")));
		MooredSkiffs.Add(K);
	}

	// head in toward the coast (-Y)
	const int32 Tier = FMath::Clamp(ActiveContract.ThreatLevel, 1, 4);
	PrizeRunLength = 60000.f + 10000.f * Tier;
	const FVector From(PlayerShip->GetActorLocation().X, PlayerShip->GetActorLocation().Y, 0.0);
	Anchorage = From + FRotator(0.f, PlayerShip->GetActorRotation().Yaw - 40.f, 0.f).Vector() * PrizeRunLength;
	PrizeClock = 0.f;
	PrizeBeacon = 0.f;
	PrizeLimit = PrizeRunLength / 1300.f + 60.f;
	NextWave = 0;
	bBoarderSent = false;

	for (int32 I = 0; I < 5; ++I)
	{
		const float A = 40.f + I * 70.f;
		const FVector At = Anchorage + FRotator(0.f, A, 0.f).Vector() * (AnchorageRadius + 900.f + 500.f * (I % 2)) + FVector(0, 0, 40);
		if (ARSGPirateSkiff* K = GetWorld()->SpawnActor<ARSGPirateSkiff>(At, FRotator(0.f, A * 2.3f, 0.f), PrizeSpawn()))
		{
			K->ConfigureAI(100.f, 0.f, 99.f);
			K->bMoored = true;
			K->bEscort = true;
			K->SetActorEnableCollision(false);
			MooredSkiffs.Add(K);
		}
	}

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->Possess(PlayerShip);
		PC->SetViewTarget(PlayerShip);
		PC->bShowMouseCursor = true;
	}
	Callout = FString::Printf(TEXT("SHIP TAKEN!  STEER FOR %s"), *RSG::AnchorageName(Tier).ToUpper());
	CalloutTime = 6.f;
	UE_LOG(LogTemp, Display, TEXT("RSGDeck prize run started: condition %.2f, %d escorts"), PrizeCaptureCondition, Escorts.Num());
}

void ARSGGameMode::SpawnPatrol(int32 Count, bool bRecovery)
{
	const int32 Tier = FMath::Clamp(ActiveContract.ThreatLevel, 1, 4);
	const FVector Fwd = (Anchorage - PlayerShip->GetActorLocation()).GetSafeNormal2D();
	const float Heading = Fwd.Rotation().Yaw;
	for (int32 I = 0; I < Count; ++I)
	{
		// patrols close in from the flanks and astern
		const float Side = ((I + NextWave) % 2 == 0) ? 1.f : -1.f;
		const bool bTeam = bRecovery && I == 0;
		const float Bearing = bTeam ? 180.f - Side * 25.f : Side * (70.f + 30.f * I);
		const FVector Dir = FRotator(0.f, Heading + Bearing, 0.f).Vector();
		const FVector Loc = PlayerShip->GetActorLocation() + Dir * (bTeam ? 9000.f : 11000.f + 700.f * I) + FVector(0, 0, 40);
		ARSGPirateSkiff* K = GetWorld()->SpawnActor<ARSGPirateSkiff>(Loc, (-Dir).Rotation(), PrizeSpawn());
		if (!K) continue;
		if (bTeam)
		{
			const float Dps = PlayerShip->Stats.TurretFireRate * PlayerShip->Stats.TurretDamage;
			K->ConfigureAI(Dps * (4.5f + 0.5f * Tier), 0.f, 99.f);
			K->MaxSpeed = FMath::Max(2600.f, PlayerShip->MaxSpeed + 800.f);
			K->TurnRate = 90.f;
			K->Accel = 1400.f;
			K->bBoarder = true;
			K->LatchSide = Side;
			K->LatchX = -400.f;
		}
		else
		{
			K->ConfigureAI(80.f + 30.f * Tier, 1.6f + 0.7f * Tier, 1.8f);
			K->MaxSpeed = 2500.f;
			K->Accel = 1200.f;
			K->FireCooldown = 1.f + 0.5f * I;
		}
		K->Speed = K->MaxSpeed * 0.7f;
		K->MakePatrol();
		K->SetTargetShip(PlayerShip);
		EnemySkiffs.Add(K);
	}
	Callout = bRecovery ? TEXT("RECOVERY TEAM INBOUND - DON'T LET THEM ABOARD!") : FString::Printf(TEXT("NAVY PATROL %d/%d CLOSING IN"), NextWave, PrizeWaves());
	CalloutTime = 3.5f;
}

int32 ARSGGameMode::PrizeWaves() const
{
	return ActiveContract.ThreatLevel >= 3 ? 3 : 2;
}

void ARSGGameMode::EndPrizeRun(bool bWon, const TCHAR* Why)
{
	URSGGameInstance* Inst = GI();
	if (!Inst || !PlayerShip) return;
	PlayerShip->StopFire();
	PlayerShip->bScripted = true;
	PlayerShip->Steer = 0.f;
	PlayerShip->Throttle = 0.f;
	PlayerShip->bEscorted = true;
	for (ARSGPirateSkiff* K : EnemySkiffs) if (IsValid(K)) K->SetTargetShip(nullptr);
	if (bWon)
	{
		const int32 Value = PrizeValue();
		const int32 Pct = FMath::RoundToInt(PrizeCondition() * 100.f);
		Inst->DeckBonus = Value - ActiveContract.RansomPayout;
		Inst->ApplyMissionResult(true, PrizeSkiffHealth, 0, TEXT(""));
		Inst->ResultNote = FString::Printf(TEXT("Delivered to %s in %d%% condition. Full ransom was $%d."), *RSG::AnchorageName(ActiveContract.ThreatLevel), Pct, ActiveContract.RansomPayout);
	}
	else
	{
		Inst->ApplyMissionResult(false, PrizeSkiffHealth, 0, Why);
		Inst->ResultNote = TEXT("No ship, no ransom.");
	}
	UE_LOG(LogTemp, Display, TEXT("RSGDeck prize run over: %s, paid %d"), bWon ? TEXT("delivered") : Why, Inst->LastPayout);
}

void ARSGGameMode::TickPrizeRun(float Dt)
{
	if (!PlayerShip) return;
	PrizeClock += Dt;
	if (PlayerShip->bDead) { EndPrizeRun(false, TEXT("Prize sunk")); return; }
	if (PlayerShip->bBoarded) { EndPrizeRun(false, TEXT("Ship retaken")); return; }

	const float Dist = PrizeDistance();
	if (Dist <= AnchorageRadius) { EndPrizeRun(true, TEXT("")); return; }
	if (PrizeClock >= PrizeLimit) { EndPrizeRun(false, TEXT("Navy cut you off")); return; }

	const float Progress = 1.f - (Dist - AnchorageRadius) / FMath::Max(1.f, PrizeRunLength - AnchorageRadius);
	const int32 Waves = PrizeWaves();
	const float At = Waves == 3 ? 0.08f + 0.3f * NextWave : 0.1f + 0.4f * NextWave;
	if (NextWave < Waves && (Progress >= At || (NextWave == 0 && PrizeClock > 12.f)))
	{
		++NextWave;
		const int32 Tier = FMath::Clamp(ActiveContract.ThreatLevel, 1, 4);
		const bool bRecovery = NextWave == Waves;
		SpawnPatrol(1 + (Tier + 1) / 2 + (NextWave > 1 ? 1 : 0), bRecovery);
	}

	// smoke beacon over the anchorage
	PrizeBeacon -= Dt;
	if (PrizeBeacon <= 0.f && Dist < 60000.f)
	{
		PrizeBeacon = 0.25f;
		if (ARSGFx* Fx = ARSGFx::Get(GetWorld())) Fx->Smoke(Anchorage + FVector(0, 0, 300), 2.5f, 0.3f);
	}
}

// ---------------- automated prize run test (-RSGPrizeTest) ----------------

void ARSGGameMode::TickPrizeTest(float Dt)
{
	URSGGameInstance* Inst = GI();
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!Inst || !PC) return;
	TestClock += Dt;
	FRGCareer& C = Inst->Career;
	auto Next = [this](int32 Step) { TestStep = Step; TestClock = 0.f; bTestTaken = false; };
	auto Timeout = [&](float T, const TCHAR* What) { if (TestClock > T) { DeckCheck(false, What); Next(99); } };
	auto Alongside = [&]()
	{
		PlayerSkiff->SetActorLocation(TargetShip->HullPoint(FVector(0.f, 1100.f, 0.f)));
		PlayerSkiff->Speed = TargetShip->Speed;
	};
	auto Sail = [&]()
	{
		ReturnToArmory();
		StartMission();
		if (PlayerSkiff) PlayerSkiff->Health = PlayerSkiff->MaxHealth;
	};
	auto Approach = [&](float Gap)
	{
		const FVector Dir = (Anchorage - PlayerShip->GetActorLocation()).GetSafeNormal2D();
		PlayerShip->SetActorLocationAndRotation(Anchorage - Dir * (AnchorageRadius + Gap) + FVector(0, 0, 80), Dir.Rotation());
		PlayerShip->Speed = PlayerShip->MaxSpeed;
	};

	switch (TestStep)
	{
	case 0:
		if (TestClock < 1.f) return;
		Inst->StartCareer(ERSGRole::Pirate);
		Inst->ContractIndex = 1;
		C.Cash = 20000;
		C.Upgrades.Add(TEXT("hmg"), 2);
		C.Upgrades.Add(TEXT("rpg"), 1);
		C.Upgrades.Add(TEXT("wingmen"), 1);
		C.MaxHp = C.HullHp = RSG::ComputePirate(C).MaxHp;
		Sail();
		DeckCheck(PlayerSkiff && TargetShip && !bPrizeRun && EnemySkiffs.Num() == 1, TEXT("raid started with a wingman"));
		if (!PlayerSkiff || !TargetShip) { Next(99); return; }
		Alongside();
		PlayerSkiff->bScripted = true;
		PlayerSkiff->AimPoint = TargetShip->GetActorLocation();
		PlayerSkiff->StartFire();
		Next(1);
		break;
	case 1:
		Alongside();
		PlayerSkiff->AimPoint = TargetShip->GetActorLocation();
		if (TestClock > 3.f)
		{
			const float Cond = PrizeCondition();
			DeckCheck(TargetShip->Suppression > 0.3f, *FString::Printf(TEXT("gunfire suppresses defenders (%.2f)"), TargetShip->Suppression));
			DeckCheck(Cond < 1.f && Cond > 0.7f, *FString::Printf(TEXT("gunfire only lightly damages the hull (%.2f)"), Cond));
			DeckCheck(PrizeValue() < ActiveContract.RansomPayout, TEXT("hull damage lowers the ransom"));
			DeckCheck(PlayerSkiff->CaptureProgress > 100.f * 3.f / PlayerSkiff->CaptureTime, TEXT("suppression speeds up capture"));
			PlayerSkiff->FireRpg();
			DeckCheck(TargetShip->Suppression > 0.95f, TEXT("rocket fully suppresses"));
			DeckShot(TEXT("30-prize-capture"));
			Next(2);
		}
		break;
	case 2:
		Alongside();
		if (TestClock < 1.f) return;
		TargetShip->Health = TargetShip->MaxHealth * 0.8f;
		PlayerSkiff->Health = 90.f;
		PlayerSkiff->CaptureProgress = 100.f;
		Next(3);
		break;
	case 3:
		if (bPrizeRun)
		{
			DeckCheck(Inst->Flow == ERSGFlow::Mission && C.Cash == 20000, TEXT("capture alone pays nothing"));
			DeckCheck(PlayerShip && PC->GetPawn() == PlayerShip.Get() && PlayerShip->bPrize && !TargetShip, TEXT("player takes the helm"));
			DeckCheck(PlayerSkiff->bEscort && !PlayerSkiff->bPlayerControlledVessel && EnemySkiffs.Num() == 0, TEXT("skiffs became escorts"));
			DeckCheck(PlayerShip->PrizeRpgDamage > 0.f && PlayerShip->Stats.TurretFireRate == RSG::ComputePirate(C).FireRate, TEXT("upgrades carry over to the prize"));
			DeckCheck(FMath::Abs(PrizeCondition() - 0.8f) < 0.03f, TEXT("condition carried over"));
			TestMark = PrizeDistance();
			// steer for the anchorage
			PlayerShip->bScripted = true;
			Next(4);
			return;
		}
		Timeout(5.f, TEXT("prize run started"));
		break;
	case 4:
	{
		const float Want = (Anchorage - PlayerShip->GetActorLocation()).Rotation().Yaw;
		PlayerShip->Steer = FMath::Clamp((float)FMath::FindDeltaAngleDegrees(PlayerShip->GetActorRotation().Yaw, Want) / 15.f, -1.f, 1.f);
		if (TestClock > 5.f)
		{
			DeckCheck(PrizeDistance() < TestMark - 2000.f, TEXT("prize closes on the anchorage"));
			DeckCheck(FVector::Dist2D(PlayerSkiff->GetActorLocation(), PlayerShip->GetActorLocation()) < 9000.f, TEXT("escort keeps up"));
			DeckShot(TEXT("31-prize-helm"));
			Next(5);
		}
		break;
	}
	case 5:
		if (TestClock < 1.f) return;
		PlayerShip->Steer = 0.f;
		PrizeClock = 13.f;
		Next(6);
		break;
	case 6:
	case 8:
	{
		if (EnemySkiffs.Num() == 0) { Timeout(5.f, TEXT("patrol spawned")); return; }
		ARSGPirateSkiff* K = EnemySkiffs[0];
		if (!bTestTaken)
		{
			bTestTaken = true;
			TestClock = 0.f;
			int32 I = 0;
			for (ARSGPirateSkiff* E : EnemySkiffs)
			{
				E->SetActorLocation(PlayerShip->HullPoint(FVector(E->bBoarder ? -300.f : 2500.f - 1500.f * I, (E->bBoarder ? E->LatchSide * 800.f : (I % 2 ? -3200.f : 3200.f)), 0.f)));
				E->MaxHealth = E->Health = 5000.f;
				++I;
			}
			CareerMark = FMath::RoundToInt(PlayerShip->Health);
			if (TestStep == 6) PlayerShip->StartFire();
		}
		PlayerShip->AimPoint = K->GetActorLocation();
		if (TestStep == 6 && TestClock > 4.f)
		{
			DeckCheck(K->bPatrol && K->Health < 5000.f, TEXT("deck gun damages patrol boats"));
			DeckCheck(PlayerShip->Health < CareerMark, TEXT("patrol damages the prize"));
			DeckShot(TEXT("32-prize-patrol"));
			PlayerShip->StopFire();
			Next(7);
		}
		else if (TestStep == 8 && TestClock > 3.f)
		{
			DeckCheck(K->bBoarder && K->bLatched && PlayerShip->BoardingThreat > 0.f, *FString::Printf(TEXT("recovery team latched on (%.0f)"), PlayerShip->BoardingThreat));
			DeckShot(TEXT("33-prize-recovery"));
			Next(9);
		}
		break;
	}
	case 7:
	{
		if (TestClock < 1.f) return;
		ARSGPirateSkiff* K = EnemySkiffs[0];
		const float Before = K->Health;
		PlayerShip->AimPoint = K->GetActorLocation();
		PlayerShip->FireWaterCannon();
		DeckCheck(K->Health <= Before - PlayerShip->PrizeRpgDamage + 0.5f && PlayerShip->WaterCooldown > 0.f, TEXT("rocket hits from the prize"));
		for (ARSGPirateSkiff* E : EnemySkiffs) E->Destroy();
		EnemySkiffs.Reset();
		NextWave = PrizeWaves() - 1;
		Approach(20000.f);
		Next(8);
		break;
	}
	case 9:
	{
		if (TestClock < 1.f) return;
		ARSGPirateSkiff* K = EnemySkiffs[0];
		PlayerShip->FlareCooldown = 0.f;
		PlayerShip->FireFlares();
		PlayerShip->WaterCooldown = 0.f;
		PlayerShip->AimPoint = K->GetActorLocation();
		PlayerShip->FireWaterCannon();
		DeckCheck(!K->bLatched, TEXT("recovery team knocked off"));
		for (ARSGPirateSkiff* E : EnemySkiffs) E->Destroy();
		EnemySkiffs.Reset();
		PlayerShip->BoardingThreat = 0.f;
		Approach(9000.f);
		Next(10);
		break;
	}
	case 10:
		if (TestClock > 2.5f) { DeckShot(TEXT("34-prize-anchorage")); Next(11); }
		break;
	case 11:
		if (TestClock < 1.f) return;
		CareerMark = PrizeValue();
		Approach(300.f);
		Next(12);
		break;
	case 12:
		if (Inst->Flow == ERSGFlow::Result)
		{
			DeckCheck(Inst->bVictory && Inst->LastPayout == CareerMark && C.Cash == 20000 + CareerMark && CareerMark < ActiveContract.RansomPayout,
				*FString::Printf(TEXT("ransom paid on delivery ($%d)"), Inst->LastPayout));
			DeckCheck(C.ShipsCaptured == 1 && Inst->ContractIndex == 2 && FMath::Abs(C.HullHp - 90.f) < 1.f, TEXT("career advanced, skiff hull kept"));
			Inst->ArmoryCursor = 0;
			DeckCheck(Inst->BuyHighlightedUpgrade() && RSG::UpgradeLevel(C, TEXT("outboards")) == 2, TEXT("ransom buys an upgrade"));
			Next(13);
			return;
		}
		Timeout(8.f, TEXT("delivery resolved"));
		break;
	case 13: if (TestClock > 1.f) { DeckShot(TEXT("35-prize-paid")); Next(14); } break;
	case 14:
		if (TestClock < 1.f) return;
		Sail();
		DeckCheck(!bPrizeRun && !PlayerShip && MooredSkiffs.Num() == 0, TEXT("prize run cleared"));
		CareerMark = C.Cash;
		TargetShip->ApplyDamage(100000.f);
		Next(15);
		break;
	case 15:
		if (Inst->Flow == ERSGFlow::Result)
		{
			DeckCheck(!Inst->bVictory && Inst->LastPayout == 0 && C.Cash == CareerMark, TEXT("sinking the target pays nothing"));
			Sail();
			PlayerSkiff->CaptureProgress = 100.f;
			Next(16);
			return;
		}
		Timeout(5.f, TEXT("sunk target resolved"));
		break;
	case 16:
		if (bPrizeRun) { PlayerShip->bBoarded = true; Next(17); return; }
		Timeout(5.f, TEXT("second prize run"));
		break;
	case 17:
		if (Inst->Flow == ERSGFlow::Result)
		{
			DeckCheck(!Inst->bVictory && Inst->ResultText.Contains(TEXT("retaken")), TEXT("a retaken ship fails the run"));
			Sail();
			PlayerSkiff->CaptureProgress = 100.f;
			Next(18);
			return;
		}
		Timeout(5.f, TEXT("retake resolved"));
		break;
	case 18:
		if (bPrizeRun) { PrizeClock = PrizeLimit; Next(19); return; }
		Timeout(5.f, TEXT("third prize run"));
		break;
	case 19:
		if (Inst->Flow == ERSGFlow::Result)
		{
			DeckCheck(!Inst->bVictory && Inst->ResultText.Contains(TEXT("Navy")), TEXT("running out of time fails the run"));
			ReturnToArmory();
			Next(99);
			return;
		}
		Timeout(5.f, TEXT("timeout resolved"));
		break;
	default:
		if (!bTestTaken) { bTestTaken = true; UE_LOG(LogTemp, Display, TEXT("RSGDeckTest RESULT %s (%d failures)"), TestFails ? TEXT("FAIL") : TEXT("PASS"), TestFails); }
		if (TestClock > 1.5f) FPlatformMisc::RequestExit(false);
		break;
	}
}
