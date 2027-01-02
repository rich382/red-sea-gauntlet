// Comeback jobs sailed in a borrowed boat after the freighter is lost, plus the career test (-RSGCareerTest).
#include "RSGGameMode.h"
#include "RSGGameInstance.h"
#include "RSGCaptainShip.h"
#include "RSGPirateSkiff.h"
#include "RSGPlayerController.h"
#include "RSGDeckFight.h"
#include "RSGSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"

namespace
{
	FActorSpawnParameters JobSpawn()
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return P;
	}

	void JobKey(APlayerController* PC, const FKey& Key, bool bDown)
	{
		if (!PC->PlayerInput) return;
		PRAGMA_DISABLE_DEPRECATION_WARNINGS
		PC->PlayerInput->InputKey(FInputKeyParams(Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.0 : 0.0));
		PRAGMA_ENABLE_DEPRECATION_WARNINGS
	}
}

void ARSGGameMode::SetupJob()
{
	PlayerShip->Throttle = 0.8f;
	CalloutTime = 5.f;
	switch (ActiveContract.Job)
	{
	case RSG::JobCourier:
		Callout = TEXT("COURIER DASH - BEAT THE CLOCK");
		break;
	case RSG::JobEscort:
		Callout = TEXT("ESCORT - KEEP THE FREIGHTER AFLOAT");
		TargetShip = GetWorld()->SpawnActor<ARSGCaptainShip>(FVector(4500.f, -2600.f, 80.f), FRotator::ZeroRotator, JobSpawn());
		if (TargetShip)
		{
			TargetShip->bEscorted = true;
			TargetShip->bPlayerControlledVessel = false;
			TargetShip->MaxHealth = TargetShip->Health = ActiveContract.TargetHp;
			TargetShip->MaxSpeed = ActiveContract.TargetSpeed;
			TargetShip->Throttle = 1.f;
			TargetShip->Speed = ActiveContract.TargetSpeed * 0.8f;
		}
		break;
	default:
		Callout = TEXT("RAIDER HUNT - SINK EVERY BOAT");
		break;
	}
}

int32 ARSGGameMode::RaidersLeft() const
{
	int32 N = 0;
	for (const ARSGPirateSkiff* K : EnemySkiffs) if (IsValid(K) && !K->bDead) ++N;
	return N;
}

int32 ARSGGameMode::RaidersTotal() const
{
	int32 N = 0;
	for (int32 C : ActiveContract.SkiffsPerWave) N += C;
	return N;
}

float ARSGGameMode::JobProgress() const
{
	if (!PlayerShip) return 0.f;
	if (ActiveContract.Job == RSG::JobHunt) return FMath::Clamp((float)PlayerShip->SkiffsDefeated / FMath::Max(1, RaidersTotal()), 0.f, 1.f);
	const ARSGCaptainShip* Lead = (ActiveContract.Job == RSG::JobEscort && TargetShip) ? TargetShip.Get() : PlayerShip.Get();
	return FMath::Clamp(Lead->DistanceTravelled / FMath::Max(1.f, ActiveContract.Distance), 0.f, 1.f);
}

void ARSGGameMode::SpawnJobWave(int32 Count)
{
	const bool bEscort = ActiveContract.Job == RSG::JobEscort && TargetShip;
	ARSGCaptainShip* Lead = bEscort ? TargetShip.Get() : PlayerShip.Get();
	const FRotator Yaw(0.f, Lead->GetActorRotation().Yaw, 0.f);
	for (int32 I = 0; I < Count; ++I)
	{
		const float Side = ((I + NextWave) % 2 == 0) ? 1.f : -1.f;
		// raiders wait ahead and to the flanks, so a fast boat has to run through them
		const float Bearing = ActiveContract.Job == RSG::JobHunt ? (I * 360.f / FMath::Max(1, Count) + NextWave * 50.f) : Side * (35.f + 22.f * I);
		const FVector Dir = FRotator(0.f, Yaw.Yaw + Bearing, 0.f).Vector();
		const FVector Loc = Lead->GetActorLocation() + Dir * (9500.f + 600.f * I) + FVector(0, 0, 40);
		ARSGPirateSkiff* K = GetWorld()->SpawnActor<ARSGPirateSkiff>(Loc, (-Dir).Rotation(), JobSpawn());
		if (!K) continue;
		K->ConfigureAI(100.f + 15.f * NextWave, ActiveContract.EnemyBulletDamage, ActiveContract.EnemyFireInterval);
		K->MaxSpeed = ActiveContract.Job == RSG::JobCourier ? 2300.f : 2200.f;
		K->Speed = K->MaxSpeed * 0.6f;
		K->FireCooldown = 1.f + 0.4f * I;
		K->SetTargetShip(bEscort && I % 3 != 2 ? TargetShip.Get() : PlayerShip.Get());
		EnemySkiffs.Add(K);
	}
	Callout = FString::Printf(TEXT("WAVE %d/%d - RAIDERS INBOUND"), NextWave, ActiveContract.TotalWaves);
	CalloutTime = 3.f;
}

void ARSGGameMode::TickJob(float Dt)
{
	URSGGameInstance* Inst = GI();
	auto Finish = [&](bool bWon, const TCHAR* Why)
	{
		PlayerShip->StopFire();
		Inst->ApplyMissionResult(bWon, PlayerShip->Health, PlayerShip->SkiffsDefeated, Why);
	};
	if (PlayerShip->bDead) { Finish(false, TEXT("Boat lost")); return; }

	const bool bMore = ActiveContract.WaveAts.IsValidIndex(NextWave);
	auto Launch = [&]()
	{
		const int32 Count = ActiveContract.SkiffsPerWave.IsValidIndex(NextWave) ? ActiveContract.SkiffsPerWave[NextWave] : 2;
		++NextWave;
		SpawnJobWave(Count);
	};

	if (ActiveContract.Job == RSG::JobHunt)
	{
		if (RaidersLeft() == 0 && MissionTime > 2.f)
		{
			if (bMore) Launch();
			else Finish(true, TEXT(""));
		}
		return;
	}

	if (ActiveContract.Job == RSG::JobEscort)
	{
		if (!TargetShip || TargetShip->bDead) { Finish(false, TEXT("Freighter sunk")); return; }
		// the freighter slows down and waits if its escort falls behind
		const float Gap = FVector::Dist2D(TargetShip->GetActorLocation(), PlayerShip->GetActorLocation());
		TargetShip->Throttle = Gap > 14000.f ? 0.2f : 1.f;
		if (Gap > 14000.f && CalloutTime <= 0.f) { Callout = TEXT("GET BACK TO THE FREIGHTER"); CalloutTime = 2.5f; }
	}

	const float Progress = JobProgress();
	if (bMore && Progress >= ActiveContract.WaveAts[NextWave]) Launch();
	if (Progress >= 1.f)
	{
		if (ActiveContract.TimeLimit > 0.f) Inst->DeckBonus = FMath::Min(1500, FMath::FloorToInt(FMath::Max(0.f, ActiveContract.TimeLimit - MissionTime)) * 40);
		if (ActiveContract.Job == RSG::JobEscort) Inst->DeckBonus = FMath::RoundToInt(1500.f * TargetShip->Health / FMath::Max(1.f, TargetShip->MaxHealth));
		Finish(true, TEXT(""));
		return;
	}
	if (ActiveContract.TimeLimit > 0.f && MissionTime >= ActiveContract.TimeLimit) Finish(false, TEXT("Out of time"));
}

// ---------------- automated career test (-RSGCareerTest) ----------------

void ARSGGameMode::TickCareerTest(float Dt)
{
	URSGGameInstance* Inst = GI();
	ARSGPlayerController* PC = Cast<ARSGPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	if (!Inst || !PC) return;
	TestClock += Dt;
	FRGCareer& C = Inst->Career;
	auto Next = [this](int32 Step) { TestStep = Step; TestClock = 0.f; bTestTaken = false; };
	auto Timeout = [&](float T, const TCHAR* What) { if (TestClock > T) { DeckCheck(false, What); Next(99); } };
	auto KillAll = [&]() { for (ARSGPirateSkiff* K : EnemySkiffs) if (K && !K->bDead) { K->ApplyDamage(100000.f); ++PlayerShip->SkiffsDefeated; } };
	// press a key through the real input stack, then release it
	auto Tap = [&](const FKey& Key, int32 Then) { JobKey(PC, Key, true); TestInput = Then; TestMark = 0.f; };
	static FKey Held;
	if (TestInput != 0)
	{
		TestMark += Dt;
		if (TestMark > 0.15f) { JobKey(PC, Held, false); const int32 T = TestInput; TestInput = 0; Next(T); }
		return;
	}
	auto Press = [&](const FKey& Key, int32 Then) { Held = Key; Tap(Key, Then); };

	switch (TestStep)
	{
	case 0:
		if (TestClock < 1.f) return;
		Inst->StartCareer(ERSGRole::Captain);
		Inst->ContractIndex = 1;
		C.Cash = 40000;
		C.Upgrades.Add(TEXT("hullArmor"), 2);
		C.Upgrades.Add(TEXT("turrets"), 2);
		C.Upgrades.Add(TEXT("securityTeam"), 1);
		C.MaxHp = C.HullHp = RSG::ComputeCaptain(C).MaxHp;
		StartMission();
		DeckCheck(PlayerShip && PlayerShip->bCanBeBoarded, TEXT("freighter can be boarded"));
		if (!PlayerShip || !bDeckAssets) { Next(99); return; }
		PlayerShip->bBoarded = true;
		Next(1);
		break;
	case 1:
		if (DeckPhase == 2 && DeckFight && !bTestTaken) { bTestTaken = true; DeckFight->Sim.StageEnd(2); DeckFight->Sim.EndT = 10.f; }
		if (Inst->Flow == ERSGFlow::Captured)
		{
			// 80% of 24000 + 10% of 34500 invested
			DeckCheck(C.bShipHeld && C.RansomDue == 22500, *FString::Printf(TEXT("ship captured, ransom $%d"), C.RansomDue));
			PC->Choose(1);
			DeckCheck(C.bShipHeld && C.Cash == 40000, TEXT("input locked right after capture"));
			Next(2);
			return;
		}
		Timeout(20.f, TEXT("capture screen shown"));
		break;
	case 2:
		if (TestClock > 4.f) { DeckShot(TEXT("20-ship-captured")); Next(3); }
		break;
	case 3: if (TestClock > 1.f) Press(EKeys::Two, 4); break;
	case 4:
		DeckCheck(C.bShipHeld && Inst->StatusLine.Contains(TEXT("elite")), TEXT("elite crew option is locked"));
		Press(EKeys::One, 5);
		break;
	case 5:
		DeckCheck(!C.bShipHeld && C.Cash == 17500 && C.RansomsPaid == 1 && RSG::UpgradeLevel(C, TEXT("hullArmor")) == 2 && Inst->Flow == ERSGFlow::Result, TEXT("ransom paid, ship and upgrades kept"));
		Press(EKeys::Enter, 6);
		break;
	case 6:
		DeckCheck(Inst->Flow == ERSGFlow::Armory && Inst->ContractIndex == 1, TEXT("back in the armory on the same contract"));
		StartMission();
		PlayerShip->ApplyDamage(100000.f);
		Next(7);
		break;
	case 7:
		if (Inst->Flow == ERSGFlow::Result)
		{
			DeckCheck(!C.bShipHeld && !C.bInLaunch, TEXT("a sunk hull is an ordinary failure"));
			ReturnToArmory();
			C.Cash = 6000;
			Inst->CaptureShip(100.f, TEXT("Crew lost to boarders"));
			DeckCheck(C.RansomDue == 28500, *FString::Printf(TEXT("repeat ransom is higher ($%d)"), C.RansomDue));
			URSGSaveGame* S = NewObject<URSGSaveGame>();
			C.Tier = Inst->ContractIndex;
			S->Career = C;
			TArray<uint8> Bytes;
			UGameplayStatics::SaveGameToMemory(S, Bytes);
			URSGSaveGame* L = Cast<URSGSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
			DeckCheck(L && L->Career.bShipHeld && L->Career.RansomDue == C.RansomDue && L->Career.Tier == 1, TEXT("capture survives save and load"));
			Next(8);
			return;
		}
		Timeout(5.f, TEXT("sunk hull resolved"));
		break;
	case 8: if (TestClock > 1.3f) Press(EKeys::One, 9); break;
	case 9:
		DeckCheck(C.bShipHeld && C.Cash == 6000, TEXT("ransom refused without the cash"));
		Press(EKeys::Three, 10);
		break;
	case 10:
		DeckCheck(C.bShipHeld && Inst->bConfirmAbandon, TEXT("abandoning asks for confirmation"));
		DeckShot(TEXT("21-abandon-confirm"));
		Next(11);
		break;
	case 11: if (TestClock > 1.f) Press(EKeys::Three, 12); break;
	case 12:
		DeckCheck(C.bInLaunch && !C.bShipHeld && C.ShipsLost == 1, TEXT("ship abandoned"));
		DeckCheck(!Inst->BuyHighlightedUpgrade(), TEXT("upgrades locked in the boat"));
		ReturnToArmory();
		DeckCheck(PlayerShip && PlayerShip->bLaunch, TEXT("armory shows the boat"));
		Next(13);
		break;
	case 13: if (TestClock > 3.f) { DeckShot(TEXT("22-comeback-jobs")); Next(14); } break;
	case 14: if (TestClock > 1.f) Press(EKeys::Enter, 15); break;
	case 15:
		DeckCheck(Inst->Flow == ERSGFlow::Mission && ActiveContract.Job == RSG::JobCourier && PlayerShip && PlayerShip->bLaunch && !PlayerShip->bCanBeBoarded, TEXT("courier job started in the boat"));
		if (Inst->Flow != ERSGFlow::Mission) { Next(99); return; }
		MissionTime = ActiveContract.TimeLimit;
		Next(16);
		break;
	case 16:
		if (Inst->Flow == ERSGFlow::Result)
		{
			DeckCheck(!Inst->bVictory && C.ComebackDone == 0 && C.bInLaunch && C.HullHp == C.MaxHp, TEXT("missed deadline fails and can be retried"));
			ReturnToArmory();
			StartMission();
			PlayerShip->DistanceTravelled = ActiveContract.Distance * 0.13f;
			Next(17);
			return;
		}
		Timeout(5.f, TEXT("deadline resolved"));
		break;
	case 17:
	case 21:
	case 25:
	{
		// let the raiders close in, fire at one, and take a picture
		if (!PlayerShip) { Next(99); return; }
		PlayerShip->Health = PlayerShip->MaxHealth;
		if (TargetShip) TargetShip->Health = TargetShip->MaxHealth * 0.8f;
		if (!bTestTaken && TestClock > 0.5f && EnemySkiffs.Num() > 0)
		{
			bTestTaken = true;
			int32 I = 0;
			for (ARSGPirateSkiff* K : EnemySkiffs)
			{
				K->SetActorLocation(PlayerShip->HullPoint(FVector(3200.f + 900.f * I, (I % 2 ? -1.f : 1.f) * (1300.f + 300.f * I), 0.f)));
				K->MaxHealth = K->Health = 5000.f;
				++I;
			}
			PlayerShip->bScripted = true;
			PlayerShip->StartFire();
		}
		if (bTestTaken && EnemySkiffs.Num() > 0) PlayerShip->AimPoint = EnemySkiffs[0]->GetActorLocation();
		if (TestClock > 4.f)
		{
			DeckCheck(EnemySkiffs.Num() > 0 && EnemySkiffs[0]->Health < 5000.f, TEXT("boat gun damages raiders"));
			DeckShot(TestStep == 17 ? TEXT("23-courier-dash") : (TestStep == 21 ? TEXT("24-freighter-escort") : TEXT("25-raider-hunt")));
			Next(TestStep + 1);
		}
		break;
	}
	case 18:
		if (TestClock < 1.f) return;
		KillAll();
		CareerMark = C.Cash;
		PlayerShip->DistanceTravelled = ActiveContract.Distance + 10.f;
		Next(19);
		break;
	case 19:
		if (Inst->Flow == ERSGFlow::Result)
		{
			DeckCheck(Inst->bVictory && C.ComebackDone == 1 && C.Cash - CareerMark == Inst->LastPayout && Inst->LastPayout > 4000 && Inst->LastPayout < 12000, *FString::Printf(TEXT("courier paid $%d"), Inst->LastPayout));
			ReturnToArmory();
			StartMission();
			DeckCheck(ActiveContract.Job == RSG::JobEscort && TargetShip, TEXT("escort job started"));
			if (!TargetShip) { Next(99); return; }
			TargetShip->ApplyDamage(100000.f);
			Next(20);
			return;
		}
		Timeout(5.f, TEXT("courier resolved"));
		break;
	case 20:
		if (Inst->Flow == ERSGFlow::Result)
		{
			DeckCheck(!Inst->bVictory && C.ComebackDone == 1, TEXT("losing the freighter fails the escort"));
			ReturnToArmory();
			StartMission();
			TargetShip->DistanceTravelled = ActiveContract.Distance * 0.41f;
			NextWave = 1;
			Next(21);
			return;
		}
		Timeout(5.f, TEXT("escort failure resolved"));
		break;
	case 22:
		if (TestClock < 1.f) return;
		DeckCheck(EnemySkiffs.Num() > 0 && EnemySkiffs[0]->TargetShip.Get() == TargetShip.Get(), TEXT("raiders attack the freighter"));
		KillAll();
		TargetShip->DistanceTravelled = ActiveContract.Distance + 10.f;
		Next(23);
		break;
	case 23:
		if (Inst->Flow == ERSGFlow::Result)
		{
			DeckCheck(Inst->bVictory && C.ComebackDone == 2, TEXT("escort completed"));
			ReturnToArmory();
			StartMission();
			DeckCheck(ActiveContract.Job == RSG::JobHunt && !TargetShip, TEXT("hunt job started"));
			Next(24);
			return;
		}
		Timeout(5.f, TEXT("escort resolved"));
		break;
	case 24:
		if (RaidersLeft() > 0) { Next(25); return; }
		Timeout(8.f, TEXT("raiders arrived"));
		break;
	case 26:
		if (TestClock < 1.f) return;
		if (Inst->Flow == ERSGFlow::Mission) { KillAll(); Timeout(10.f, TEXT("hunt waves cleared")); return; }
		DeckCheck(Inst->bVictory && NextWave == 3 && !C.bInLaunch && Inst->ContractIndex == 0, TEXT("hunt won, new ship awarded one tier down"));
		DeckCheck(RSG::UpgradeLevel(C, TEXT("hullArmor")) == 1 && RSG::UpgradeLevel(C, TEXT("turrets")) == 2 && RSG::UpgradeLevel(C, TEXT("waterCannon")) == 1 && C.MaxHp == 265.f, TEXT("half the upgrades carried over"));
		Next(27);
		break;
	case 27: if (TestClock > 1.f) { DeckShot(TEXT("26-new-ship")); Next(28); } break;
	case 28:
		if (TestClock < 1.f) return;
		ReturnToArmory();
		StartMission();
		DeckCheck(PlayerShip && !PlayerShip->bLaunch && PlayerShip->bCanBeBoarded && ActiveContract.Job == 0, TEXT("sailing a freighter again"));
		ReturnToArmory();
		Next(99);
		break;
	default:
		if (!bTestTaken) { bTestTaken = true; UE_LOG(LogTemp, Display, TEXT("RSGDeckTest RESULT %s (%d failures)"), TestFails ? TEXT("FAIL") : TEXT("PASS"), TestFails); }
		if (TestClock > 1.5f) FPlatformMisc::RequestExit(false);
		break;
	}
}
