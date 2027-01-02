#include "RSGGameMode.h"
#include "GameFramework/SpringArmComponent.h"
#include "RSGGameInstance.h"
#include "RSGWorldSetup.h"
#include "RSGOceanActor.h"
#include "RSGCaptainShip.h"
#include "RSGPirateSkiff.h"
#include "RSGHUD.h"
#include "RSGPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "RSGFx.h"
#include "RSGDeckFight.h"
#include "GameFramework/PlayerController.h"

ARSGGameMode::ARSGGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	HUDClass = ARSGHUD::StaticClass();
	PlayerControllerClass = ARSGPlayerController::StaticClass();
}

URSGGameInstance* ARSGGameMode::GI() const
{
	return Cast<URSGGameInstance>(GetGameInstance());
}

void ARSGGameMode::BeginPlay()
{
	Super::BeginPlay();
	Ocean = URSGWorldSetup::EnsureMaritimeWorld(GetWorld());
	SpawnShowcase();
	bDeckAssets = ARSGDeckFight::AssetsAvailable();
	if (URSGGameInstance* Inst = GI())
	{
		if (Inst->bScreenshotRun)
		{
			ScreenshotStep = 0;
			ScreenshotTimer = 0.f;
		}
	}
}

void ARSGGameMode::SpawnShowcase()
{
	if (bShowcaseSpawned)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	PlayerShip = GetWorld()->SpawnActor<ARSGCaptainShip>(FVector(0.f, 0.f, 80.f), FRotator(0.f, 20.f, 0.f), Params);
	if (PlayerShip)
	{
		PlayerShip->bPlayerControlledVessel = false;
		PlayerShip->Throttle = 0.35f;
		if (GI())
		{
			PlayerShip->ConfigureFromCareer(GI()->Career);
		}
		if (PlayerShip->bLaunch)
		{
			// three-quarter view, framed to the right of the job list
			PlayerShip->CameraBoom->TargetArmLength = 1900.f;
			PlayerShip->CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
			PlayerShip->CameraBoom->SetRelativeRotation(FRotator(-12.f, -55.f, 0.f));
			PlayerShip->CameraBoom->SocketOffset = FVector(0.f, -700.f, 0.f);
		}
	}
	const int32 NumSkiffs = (PlayerShip && PlayerShip->bLaunch) ? 0 : 2;
	for (int32 I = 0; I < NumSkiffs; ++I)
	{
		ARSGPirateSkiff* Skiff = GetWorld()->SpawnActor<ARSGPirateSkiff>(FVector(-1800.f - I * 700.f, 2200.f + I * 400.f, 40.f), FRotator(0.f, -30.f, 0.f), Params);
		if (Skiff)
		{
			Skiff->ConfigureAI(90.f, 0.f, 99.f);
			Skiff->SetTargetShip(PlayerShip);
			EnemySkiffs.Add(Skiff);
		}
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (PlayerShip)
		{
			PC->SetViewTarget(PlayerShip);
		}
	}
	bShowcaseSpawned = true;
}

void ARSGGameMode::ClearMissionActors()
{
	bPrizeRun = false;
	ClearDeck();
	for (ARSGPirateSkiff* Skiff : EnemySkiffs)
	{
		if (Skiff)
		{
			Skiff->Destroy();
		}
	}
	EnemySkiffs.Reset();
	if (PlayerSkiff)
	{
		PlayerSkiff->Destroy();
		PlayerSkiff = nullptr;
	}
	if (TargetShip && TargetShip != PlayerShip)
	{
		TargetShip->Destroy();
		TargetShip = nullptr;
	}
}

void ARSGGameMode::StartMission()
{
	URSGGameInstance* Inst = GI();
	if (!Inst)
	{
		return;
	}
	ClearMissionActors();
	if (PlayerShip)
	{
		PlayerShip->Destroy();
		PlayerShip = nullptr;
	}
	bShowcaseSpawned = false;
	ActiveContract = Inst->CurrentContract();
	NextWave = 0;
	MissionTime = 0.f;
	DeckFights = 0;
	bBoarderSent = false;
	Inst->DeckBonus = 0;
	Callout = TEXT("ALL AHEAD — PIRATE WATERS");
	CalloutTime = 3.5f;
	Inst->Flow = ERSGFlow::Mission;
	if (Inst->Career.Role == ERSGRole::Captain)
	{
		SpawnCaptainMission();
	}
	else
	{
		if (!Inst->bScreenshotRun) { Callout = TEXT("TAKE THE SHIP INTACT - DON'T SINK IT"); CalloutTime = 5.f; }
		SpawnPirateMission();
	}
}

void ARSGGameMode::SpawnCaptainMission()
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	PlayerShip = GetWorld()->SpawnActor<ARSGCaptainShip>(FVector(0.f, 0.f, 80.f), FRotator::ZeroRotator, Params);
	if (!PlayerShip)
	{
		return;
	}
	PlayerShip->ConfigureFromCareer(GI()->Career);
	PlayerShip->bPlayerControlledVessel = true;
	PlayerShip->Throttle = 0.7f;
	PlayerShip->bCanBeBoarded = bDeckAssets && !GI()->bScreenshotRun && !PlayerShip->bLaunch;
	if (ActiveContract.Job != 0) SetupJob();
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->Possess(PlayerShip);
		PC->SetViewTarget(PlayerShip);
		PC->bShowMouseCursor = true;
	}
}

void ARSGGameMode::SpawnPirateMission()
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	TargetShip = GetWorld()->SpawnActor<ARSGCaptainShip>(FVector(6000.f, 0.f, 80.f), FRotator::ZeroRotator, Params);
	PlayerSkiff = GetWorld()->SpawnActor<ARSGPirateSkiff>(FVector(0.f, 0.f, 40.f), FRotator::ZeroRotator, Params);
	if (TargetShip)
	{
		TargetShip->bPlayerControlledVessel = false;
		TargetShip->Throttle = 0.55f;
		TargetShip->MaxSpeed = ActiveContract.TargetSpeed;
		TargetShip->MaxHealth = TargetShip->Health = ActiveContract.TargetHp;
		TargetShip->ConfigureDefense(ActiveContract.ThreatLevel);
	}
	if (PlayerSkiff)
	{
		PlayerSkiff->ConfigureFromCareer(GI()->Career);
		PlayerSkiff->bPlayerControlledVessel = true;
		PlayerSkiff->SetTargetShip(TargetShip);
		PlayerSkiff->Throttle = 0.8f;
		PlayerSkiff->CaptureTime *= ActiveContract.CaptureTime / 12.f;
		if (!GI()->bScreenshotRun)
		{
			for (int32 I = 0; I < PlayerSkiff->Stats.WingmanCount; ++I)
			{
				const float Side = (I % 2 == 0) ? 1.f : -1.f;
				if (ARSGPirateSkiff* W = GetWorld()->SpawnActor<ARSGPirateSkiff>(FVector(-600.f * I, Side * (1200.f + 500.f * I), 40.f), FRotator::ZeroRotator, Params))
				{
					W->ConfigureAI(90.f, 4.f, 1.2f);
					W->bWingman = true;
					W->WingOffset = Side * (800.f + 400.f * I);
					W->SetTargetShip(TargetShip);
					EnemySkiffs.Add(W);
				}
			}
		}
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->Possess(PlayerSkiff);
		PC->SetViewTarget(PlayerSkiff);
		PC->bShowMouseCursor = true;
	}
}

void ARSGGameMode::SpawnWave(int32 Count)
{
	if (!PlayerShip)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 I = 0; I < Count; ++I)
	{
		const float Side = (I % 2 == 0) ? 1.f : -1.f;
		const float Dist = (GI() && GI()->bScreenshotRun) ? 5200.f : 3500.f;
		const FVector Loc = PlayerShip->GetActorLocation() + FVector(-Dist - I * 400.f, Side * (2800.f + I * 350.f), 40.f);
		ARSGPirateSkiff* Skiff = GetWorld()->SpawnActor<ARSGPirateSkiff>(Loc, PlayerShip->GetActorRotation(), Params);
		if (Skiff)
		{
			Skiff->ConfigureAI(90.f + ActiveContract.ThreatLevel * 18.f, ActiveContract.EnemyBulletDamage, ActiveContract.EnemyFireInterval);
			Skiff->SetTargetShip(PlayerShip);
			EnemySkiffs.Add(Skiff);
		}
	}
	Callout = FString::Printf(TEXT("WAVE %d/%d — SKIFFS INBOUND"), NextWave, ActiveContract.TotalWaves);
	CalloutTime = 3.2f;
	if (PlayerShip->bCanBeBoarded && !bBoarderSent && NextWave >= 2) SpawnBoarder();
}

void ARSGGameMode::TickCaptainMission(float Dt)
{
	if (!PlayerShip)
	{
		return;
	}
	if (ActiveContract.Job != 0) { TickJob(Dt); return; }
	const float Progress = ActiveContract.Distance > 1.f ? PlayerShip->DistanceTravelled / ActiveContract.Distance : 1.f;
	if (ActiveContract.WaveAts.IsValidIndex(NextWave) && Progress >= ActiveContract.WaveAts[NextWave])
	{
		const int32 Count = ActiveContract.SkiffsPerWave.IsValidIndex(NextWave) ? ActiveContract.SkiffsPerWave[NextWave] : 2;
		++NextWave;
		SpawnWave(Count);
	}
	if (PlayerShip->bBoarded && !PlayerShip->bDead)
	{
		BeginBoarding();
		return;
	}
	if (PlayerShip->bDead || (!bDeckAssets && PlayerShip->BoardingThreat >= 99.f))
	{
		if (PlayerShip->bDead) GI()->ApplyMissionResult(false, PlayerShip->Health, PlayerShip->SkiffsDefeated, TEXT("Hull lost"));
		else GI()->CaptureShip(PlayerShip->Health, TEXT("Overrun by boarders"));
		return;
	}
	if (Progress >= 1.f)
	{
		GI()->ApplyMissionResult(true, PlayerShip->Health, PlayerShip->SkiffsDefeated, TEXT(""));
	}
}

void ARSGGameMode::TickPirateMission(float Dt)
{
	if (bPrizeRun) { TickPrizeRun(Dt); return; }
	if (!PlayerSkiff || !TargetShip)
	{
		return;
	}
	if (PlayerSkiff->bDead)
	{
		GI()->ApplyMissionResult(false, PlayerSkiff->Health, 0, TEXT("Skiff destroyed"));
		return;
	}
	if (TargetShip->bDead)
	{
		GI()->bNoSalvage = true;
		GI()->ApplyMissionResult(false, PlayerSkiff->Health, 0, TEXT("Target sunk"));
		GI()->ResultNote = TEXT("A sunk ship earns no ransom. Take the next one intact.");
		return;
	}
	if (PlayerSkiff->CaptureProgress >= 100.f)
	{
		BeginPrizeRun();
		return;
	}
	if (TargetShip->DistanceTravelled >= ActiveContract.Distance)
	{
		GI()->ApplyMissionResult(false, PlayerSkiff->Health, 0, TEXT("Target escaped"));
	}
}

void ARSGGameMode::ReturnToArmory()
{
	if (URSGGameInstance* Inst = GI())
	{
		Inst->Flow = Inst->Career.bShipHeld ? ERSGFlow::Captured : ERSGFlow::Armory;
	}
	ClearMissionActors();
	if (PlayerShip)
	{
		PlayerShip->Destroy();
		PlayerShip = nullptr;
	}
	bShowcaseSpawned = false;
	SpawnShowcase();
}

void ARSGGameMode::TogglePause()
{
	if (URSGGameInstance* Inst = GI())
	{
		ARSGPlayerController* PC = Cast<ARSGPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
		if (Inst->Flow == ERSGFlow::Mission)
		{
			Inst->Flow = ERSGFlow::Paused;
			if (PC && DeckFight) PC->SetDeckInput(false);
			UGameplayStatics::SetGamePaused(this, true);
		}
		else if (Inst->Flow == ERSGFlow::Paused)
		{
			Inst->Flow = ERSGFlow::Mission;
			UGameplayStatics::SetGamePaused(this, false);
			if (PC && DeckFight) PC->SetDeckInput(true);
		}
	}
}

namespace
{
	constexpr int32 NumShots = 9;
	const TCHAR* ShotNames[NumShots] = { TEXT("01-captain-bridge-deck"), TEXT("02-pirate-skiff-attack"), TEXT("03-hero-cargo-ocean"), TEXT("04-combat"), TEXT("05-explosion"), TEXT("06-flares"), TEXT("07-water-cannon"), TEXT("08-crew"), TEXT("09-guards") };
}

void ARSGGameMode::StageShot(int32 Index)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !GI()) return;
	GI()->StartCareer(Index == 1 ? ERSGRole::Pirate : ERSGRole::Captain);
	StartMission();
	CalloutTime = 0.f;
	ShotStage = 0;
	if (ARSGFx* Fx = ARSGFx::Get(GetWorld())) Fx->ClearAll();

	ARSGCaptainShip* Ship = PlayerShip ? PlayerShip.Get() : TargetShip.Get();
	if (!Ship) return;
	Ship->SetActorLocationAndRotation(FVector(0, 0, 0), FRotator::ZeroRotator);
	Ship->bScripted = true;
	Ship->Throttle = 0.7f;
	Ship->Speed = Ship->MaxSpeed * 0.7f;
	Ship->AimPoint = FVector(20000, 8000, 0);

	auto Place = [Ship](ARSGPirateSkiff* K, const FVector& Off, float Yaw)
	{
		if (!K) return;
		K->SetActorLocationAndRotation(Ship->GetActorLocation() + Off, FRotator(0, Yaw, 0));
		K->bScripted = true;
		K->MaxSpeed = Ship->MaxSpeed * 0.875f;
		K->Throttle = 0.8f;
		K->Speed = Ship->Speed;
	};
	if (Index == 1) Place(PlayerSkiff, FVector(-2600, 3000, 0), -6.f);
	if (Index == 8) Ship->AimPoint = FVector(6000, 9000, 0);
	if (Index >= 3 && Index != 5 && Index != 8)
	{
		SpawnWave(3);
		CalloutTime = 0.f;
		const FVector Offs[3] = { FVector(2200, 2800, 0), FVector(3800, 3600, 0), FVector(200, 3400, 0) };
		for (int32 I = 0; I < EnemySkiffs.Num() && I < 3; ++I) Place(EnemySkiffs[I], Offs[I], -8.f + I * 4.f);
		if (Index == 7 && EnemySkiffs.Num() >= 3)
		{
			Place(EnemySkiffs[0], FVector(-1500, 2600, 0), -10.f);
			Place(EnemySkiffs[1], FVector(-9000, 9000, 0), 0.f);
			Place(EnemySkiffs[2], FVector(-9500, -9000, 0), 0.f);
		}
		if (Index == 6 && EnemySkiffs.Num() >= 3)
		{
			Place(EnemySkiffs[0], FVector(2600, -3200, 0), 5.f);
			Place(EnemySkiffs[1], FVector(-9000, 9000, 0), 0.f);
			Place(EnemySkiffs[2], FVector(-9500, -9000, 0), 0.f);
		}
	}

	if (!ShotCam)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ShotCam = GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (ShotCam) ShotCam->GetCameraComponent()->SetConstraintAspectRatio(false);
	}
	if (ShotCam)
	{
		ShotCam->GetCameraComponent()->SetFieldOfView(Index == 0 || Index == 5 ? 75.f : (Index >= 7 ? 55.f : 65.f));
		UpdateShotCamera();
		PC->SetViewTarget(ShotCam);
	}
}

void ARSGGameMode::UpdateShotCamera()
{
	ARSGCaptainShip* Ship = PlayerShip ? PlayerShip.Get() : TargetShip.Get();
	if (!Ship || !ShotCam) return;
	FVector S = Ship->GetActorLocation();
	S.Z = 0;
	FVector CamLoc, LookAt;
	switch (ScreenshotStep)
	{
	case 0: CamLoc = S + FVector(-1500, 900, 1900); LookAt = S + FVector(3000, -200, 600); break;
	case 1:
	{
		const FVector K = PlayerSkiff ? FVector(PlayerSkiff->GetActorLocation().X, PlayerSkiff->GetActorLocation().Y, 0) : S;
		CamLoc = K + FVector(-1250, 600, 430); LookAt = FMath::Lerp(K, S, 0.25f) + FVector(700, 0, 150); break;
	}
	case 2: CamLoc = S + FVector(5600, 4800, 1100); LookAt = S + FVector(-300, 0, 700); break;
	case 4:
	{
		const FVector K = EnemySkiffs.Num() > 2 && EnemySkiffs[2] ? FVector(EnemySkiffs[2]->GetActorLocation().X, EnemySkiffs[2]->GetActorLocation().Y, 0) : S;
		CamLoc = K + FVector(-1800, 2600, 700); LookAt = K + FVector(0, 0, 450); break;
	}
	case 5: CamLoc = S + FVector(-8500, 2500, 1800); LookAt = S + FVector(-1500, 0, 1800); break;
	case 6: CamLoc = S + FVector(6500, -5500, 1600); LookAt = S + FVector(2200, -1600, 300); break;
	case 7:
	{
		const FVector K = EnemySkiffs.Num() > 0 && EnemySkiffs[0] ? FVector(EnemySkiffs[0]->GetActorLocation().X, EnemySkiffs[0]->GetActorLocation().Y, 0) : S;
		CamLoc = K + FVector(620, 620, 330); LookAt = K + FVector(-20, 0, 90); break;
	}
	case 8: CamLoc = S + FVector(900, 1000, 1000); LookAt = S + FVector(0, 200, 700); break;
	default: CamLoc = S + FVector(-3800, 7200, 1500); LookAt = S + FVector(600, 1400, 700); break;
	}
	ShotCam->SetActorLocationAndRotation(CamLoc, (LookAt - CamLoc).Rotation());
}

static AHUD* PC_Hud(UWorld* W)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(W, 0);
	return PC ? PC->GetHUD() : nullptr;
}

void ARSGGameMode::CaptureShowcaseShot(int32 Index)
{
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Screenshots"));
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString File = Dir / ShotNames[Index] + TEXT(".png");
	if (AHUD* Hud = PC_Hud(GetWorld())) Hud->bShowHUD = Index < 2 || Index == 3;
	FScreenshotRequest::RequestScreenshot(File, true, false);
	UE_LOG(LogTemp, Display, TEXT("RSGShot %s"), ShotNames[Index]);
}

void ARSGGameMode::TickScreenshot(float Dt)
{
	if (ScreenshotStep >= NumShots)
	{
		ScreenshotTimer += Dt;
		if (ScreenshotTimer > 2.f) FPlatformMisc::RequestExit(false);
		return;
	}
	if (ScreenshotTimer == 0.f && !bShotTaken)
	{
		StageShot(ScreenshotStep);
		ShotFxClock = 0.f;
	}
	ScreenshotTimer += FMath::Max(Dt, 0.0001f);
	const float Settle = ScreenshotStep == 0 ? 14.f : 6.f;

	// keep staged skiffs cruising alongside
	for (ARSGPirateSkiff* K : EnemySkiffs) if (K) { K->Throttle = 0.8f; K->Steer = 0.f; }
	if (PlayerSkiff) { PlayerSkiff->Throttle = 0.8f; PlayerSkiff->Steer = 0.f; }
	UpdateShotCamera();

	ARSGFx* Fx = ARSGFx::Get(GetWorld());
	const float Left = Settle - ScreenshotTimer;
	auto Once = [&](int32 Bit, float At) { if (Left < At && !(ShotStage & Bit)) { ShotStage |= Bit; return true; } return false; };
	if (Fx && !bShotTaken && Left < 3.f)
	{
		const bool bThree = PlayerShip && EnemySkiffs.Num() >= 3;
		if (ScreenshotStep == 7 && bThree) EnemySkiffs[0]->AimGun(PlayerShip->HullPoint(FVector(1500, 500, 200)));
		if (ScreenshotStep == 8 && PlayerShip) PlayerShip->AimGuards(PlayerShip->HullPoint(FVector(2500, 4000, 0)));
		if (ScreenshotStep == 3 && bThree) PlayerShip->AimGuards(EnemySkiffs[0]->GetActorLocation());
		if (ScreenshotStep == 3 && bThree)
		{
			if (Once(1, 1.3f)) PlayerShip->FireFlares();
			if (Once(2, 0.5f)) EnemySkiffs[2]->ApplyDamage(100000.f);
			if (Once(4, 2.6f)) Fx->Explosion(EnemySkiffs[1]->GetActorLocation() + FVector(1500, -1200, 100), 0.8f, true);
		}
		if (ScreenshotStep == 4 && bThree && Once(1, 0.35f)) EnemySkiffs[2]->ApplyDamage(100000.f);
		if (ScreenshotStep == 5 && PlayerShip && Once(1, 1.5f)) PlayerShip->FireFlares();
		if (ScreenshotStep == 6 && bThree && Once(1, 1.3f)) PlayerShip->FireWaterCannon();

		ShotFxClock -= Dt;
		if (ShotFxClock <= 0.f && Left < 2.5f)
		{
			ShotFxClock = 0.1f;
			if (ScreenshotStep == 1 && PlayerSkiff) PlayerSkiff->FireAtShipFx();
			if (ScreenshotStep == 7 && bThree && Left < 0.25f) EnemySkiffs[0]->FireAtShipFx();
			if (ScreenshotStep == 3 && bThree)
			{
				PlayerShip->AimPoint = EnemySkiffs[0]->GetActorLocation();
				PlayerShip->FireShotFx(EnemySkiffs[0]->GetActorLocation() + FVector(0, 0, 60), FMath::FRand() < 0.5f);
				EnemySkiffs[FMath::RandRange(0, 1)]->FireAtShipFx();
			}
		}
	}

	if (!bShotTaken && ScreenshotTimer >= Settle)
	{
		CaptureShowcaseShot(ScreenshotStep);
		bShotTaken = true;
		ScreenshotTimer = 0.f;
	}
	else if (bShotTaken && ScreenshotTimer > 1.5f)
	{
		++ScreenshotStep;
		bShotTaken = false;
		ScreenshotTimer = 0.f;
	}
}

void ARSGGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	CalloutTime = FMath::Max(0.f, CalloutTime - DeltaSeconds);
	URSGGameInstance* Inst = GI();
	if (!Inst)
	{
		return;
	}
	if (Inst->bScreenshotRun)
	{
		MissionTime += DeltaSeconds;
		if (Inst->Flow != ERSGFlow::Mission)
		{
			Inst->Flow = ERSGFlow::Mission;
		}
		TickScreenshot(DeltaSeconds);
		return;
	}
	if (Inst->Flow == ERSGFlow::Captured) Inst->CapturedClock += DeltaSeconds;
	if (Inst->bPrizeTest) TickPrizeTest(DeltaSeconds);
	else if (Inst->bCareerTest) TickCareerTest(DeltaSeconds);
	else if (Inst->bDeckTest) TickDeckTest(DeltaSeconds);
	if (DeckPhase != 0 || DeckFade > 0.f)
	{
		if (Inst->Flow == ERSGFlow::Mission) TickDeck(DeltaSeconds);
		if (DeckPhase != 0) return;
	}
	if (Inst->Flow == ERSGFlow::Mission)
	{
		MissionTime += DeltaSeconds;
		if (Inst->Career.Role == ERSGRole::Captain)
		{
			TickCaptainMission(DeltaSeconds);
		}
		else
		{
			TickPirateMission(DeltaSeconds);
		}
	}
}
