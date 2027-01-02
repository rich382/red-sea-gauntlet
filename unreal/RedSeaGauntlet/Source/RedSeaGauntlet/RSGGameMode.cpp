#include "RSGGameMode.h"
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
	}
	for (int32 I = 0; I < 2; ++I)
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
	Callout = TEXT("ALL AHEAD — PIRATE WATERS");
	CalloutTime = 3.5f;
	Inst->Flow = ERSGFlow::Mission;
	if (Inst->Career.Role == ERSGRole::Captain)
	{
		SpawnCaptainMission();
	}
	else
	{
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
	}
	if (PlayerSkiff)
	{
		PlayerSkiff->ConfigureFromCareer(GI()->Career);
		PlayerSkiff->bPlayerControlledVessel = true;
		PlayerSkiff->SetTargetShip(TargetShip);
		PlayerSkiff->Throttle = 0.8f;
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
}

void ARSGGameMode::TickCaptainMission(float Dt)
{
	if (!PlayerShip)
	{
		return;
	}
	const float Progress = ActiveContract.Distance > 1.f ? PlayerShip->DistanceTravelled / ActiveContract.Distance : 1.f;
	if (ActiveContract.WaveAts.IsValidIndex(NextWave) && Progress >= ActiveContract.WaveAts[NextWave])
	{
		const int32 Count = ActiveContract.SkiffsPerWave.IsValidIndex(NextWave) ? ActiveContract.SkiffsPerWave[NextWave] : 2;
		++NextWave;
		SpawnWave(Count);
	}
	if (PlayerShip->bDead || PlayerShip->BoardingThreat >= 99.f)
	{
		GI()->ApplyMissionResult(false, PlayerShip->Health, PlayerShip->SkiffsDefeated, TEXT("Hull lost"));
		return;
	}
	if (Progress >= 1.f)
	{
		GI()->ApplyMissionResult(true, PlayerShip->Health, PlayerShip->SkiffsDefeated, TEXT(""));
	}
}

void ARSGGameMode::TickPirateMission(float Dt)
{
	if (!PlayerSkiff || !TargetShip)
	{
		return;
	}
	if (PlayerSkiff->bDead)
	{
		GI()->ApplyMissionResult(false, PlayerSkiff->Health, 0, TEXT("Skiff destroyed"));
		return;
	}
	if (PlayerSkiff->CaptureProgress >= 100.f || TargetShip->bDead)
	{
		GI()->ApplyMissionResult(true, PlayerSkiff->Health, 0, TEXT(""));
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
		Inst->Flow = ERSGFlow::Armory;
	}
	ClearMissionActors();
	if (PlayerShip)
	{
		PlayerShip->Destroy();
		PlayerShip = nullptr;
	}
	SpawnShowcase();
}

void ARSGGameMode::TogglePause()
{
	if (URSGGameInstance* Inst = GI())
	{
		if (Inst->Flow == ERSGFlow::Mission)
		{
			Inst->Flow = ERSGFlow::Paused;
			UGameplayStatics::SetGamePaused(this, true);
		}
		else if (Inst->Flow == ERSGFlow::Paused)
		{
			Inst->Flow = ERSGFlow::Mission;
			UGameplayStatics::SetGamePaused(this, false);
		}
	}
}

namespace
{
	const TCHAR* ShotNames[4] = { TEXT("01-captain-bridge-deck"), TEXT("02-pirate-skiff-attack"), TEXT("03-hero-cargo-ocean"), TEXT("04-combat") };
}

void ARSGGameMode::StageShot(int32 Index)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !GI()) return;
	GI()->StartCareer(Index == 1 ? ERSGRole::Pirate : ERSGRole::Captain);
	StartMission();
	CalloutTime = 0.f;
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
	if (Index == 3)
	{
		SpawnWave(3);
		CalloutTime = 0.f;
		const FVector Offs[3] = { FVector(2200, 2800, 0), FVector(3800, 3600, 0), FVector(200, 3400, 0) };
		for (int32 I = 0; I < EnemySkiffs.Num() && I < 3; ++I) Place(EnemySkiffs[I], Offs[I], -8.f + I * 4.f);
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
		ShotCam->GetCameraComponent()->SetFieldOfView(Index == 0 ? 75.f : 65.f);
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
	case 0: CamLoc = S + FVector(-1500, 900, 1700); LookAt = S + FVector(3000, -200, 500); break;
	case 1:
	{
		const FVector K = PlayerSkiff ? FVector(PlayerSkiff->GetActorLocation().X, PlayerSkiff->GetActorLocation().Y, 0) : S;
		CamLoc = K + FVector(-1500, 700, 420); LookAt = FMath::Lerp(K, S, 0.3f) + FVector(900, 0, 150); break;
	}
	case 2: CamLoc = S + FVector(5600, 4800, 900); LookAt = S + FVector(-300, 0, 700); break;
	default: CamLoc = S + FVector(-3200, 6800, 1300); LookAt = S + FVector(1200, 1600, 300); break;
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
	if (AHUD* Hud = PC_Hud(GetWorld())) Hud->bShowHUD = Index < 2;
	FScreenshotRequest::RequestScreenshot(File, true, false);
	UE_LOG(LogTemp, Display, TEXT("RSGShot %s"), ShotNames[Index]);
}

void ARSGGameMode::TickScreenshot(float Dt)
{
	if (ScreenshotStep > 3)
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
	if (Fx && !bShotTaken && Left < 2.5f)
	{
		ShotFxClock -= Dt;
		if (ShotFxClock <= 0.f)
		{
			ShotFxClock = 0.13f;
			if (ScreenshotStep == 1 && PlayerSkiff) PlayerSkiff->FireAtShipFx();
			if (ScreenshotStep == 3 && PlayerShip && EnemySkiffs.Num() >= 3)
			{
				PlayerShip->AimPoint = EnemySkiffs[0]->GetActorLocation();
				PlayerShip->FireShotFx(EnemySkiffs[0]->GetActorLocation() + FVector(0, 0, 60), FMath::FRand() < 0.5f);
				EnemySkiffs[FMath::RandRange(0, 1)]->FireAtShipFx();
				if (!EnemySkiffs[2]->bDead && Left < 0.6f) EnemySkiffs[2]->ApplyDamage(100000.f);
				if (Left < 1.1f && PlayerShip->FlaresLeft > 0 && PlayerShip->FlareCooldown <= 0.f) PlayerShip->FireFlares();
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
