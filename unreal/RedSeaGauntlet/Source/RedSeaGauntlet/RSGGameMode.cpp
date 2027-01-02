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
			Inst->StartCareer(ERSGRole::Captain);
			StartMission();
			SpawnWave(3);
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

void ARSGGameMode::CaptureShowcaseShot(int32 Index)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return;
	}

	FVector ShipLoc(0.f, 0.f, 80.f);
	if (PlayerShip)
	{
		ShipLoc = PlayerShip->GetActorLocation();
	}
	else if (TargetShip)
	{
		ShipLoc = TargetShip->GetActorLocation();
	}

	FVector SkiffLoc = ShipLoc + FVector(-2200.f, 900.f, 40.f);
	if (PlayerSkiff)
	{
		SkiffLoc = PlayerSkiff->GetActorLocation();
	}
	else if (EnemySkiffs.Num() > 0 && EnemySkiffs[0])
	{
		SkiffLoc = EnemySkiffs[0]->GetActorLocation();
	}

	FVector CamLoc;
	FVector LookAt;
	FString Name;
	if (Index == 0)
	{
		CamLoc = ShipLoc + FVector(-1680.f, 160.f, 1420.f);
		LookAt = ShipLoc + FVector(2600.f, 40.f, 380.f);
		Name = TEXT("01-captain-bridge-deck");
	}
	else if (Index == 1)
	{
		if (PlayerSkiff && TargetShip)
		{
			PlayerSkiff->SetActorLocation(TargetShip->GetActorLocation() + FVector(-1600.f, 1100.f, 40.f));
			PlayerSkiff->SetActorRotation((TargetShip->GetActorLocation() - PlayerSkiff->GetActorLocation()).Rotation());
			SkiffLoc = PlayerSkiff->GetActorLocation();
			ShipLoc = TargetShip->GetActorLocation();
		}
		CamLoc = SkiffLoc + FVector(-620.f, 480.f, 180.f);
		LookAt = (SkiffLoc * 0.35f) + (ShipLoc * 0.65f) + FVector(0.f, 0.f, 220.f);
		Name = TEXT("02-pirate-skiff-attack");
	}
	else
	{
		CamLoc = ShipLoc + FVector(-2800.f, -2400.f, 980.f);
		LookAt = ShipLoc + FVector(200.f, 0.f, 320.f);
		Name = TEXT("03-hero-cargo-ocean");
	}

	const FRotator CamRot = (LookAt - CamLoc).Rotation();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(CamLoc, CamRot, Params);
	if (Cam)
	{
		PC->SetViewTarget(Cam);
		PC->SetControlRotation(CamRot);
	}

	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Screenshots"));
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString File = Dir / Name + TEXT(".png");
	FScreenshotRequest::RequestScreenshot(File, true, false);
	UE_LOG(LogTemp, Display, TEXT("RSGShot %s cam=%s look=%s"), *Name, *CamLoc.ToString(), *LookAt.ToString());
}

void ARSGGameMode::TickScreenshot(float Dt)
{
	ScreenshotTimer += Dt;
	if (ScreenshotStep == 0 && ScreenshotTimer > 8.0f)
	{
		if (GI() && GI()->Career.Role == ERSGRole::Captain && PlayerShip)
		{
			PlayerShip->bFiring = true;
		}
		CaptureShowcaseShot(0);
		ScreenshotStep = 1;
		ScreenshotTimer = 0.f;
	}
	else if (ScreenshotStep == 1 && ScreenshotTimer > 1.8f)
	{
		if (GI())
		{
			GI()->StartCareer(ERSGRole::Pirate);
			StartMission();
		}
		ScreenshotStep = 2;
		ScreenshotTimer = 0.f;
	}
	else if (ScreenshotStep == 2 && ScreenshotTimer > 1.2f)
	{
		CaptureShowcaseShot(1);
		ScreenshotStep = 3;
		ScreenshotTimer = 0.f;
	}
	else if (ScreenshotStep == 3 && ScreenshotTimer > 1.8f)
	{
		if (GI())
		{
			GI()->StartCareer(ERSGRole::Captain);
			StartMission();
		}
		ScreenshotStep = 4;
		ScreenshotTimer = 0.f;
	}
	else if (ScreenshotStep == 4 && ScreenshotTimer > 1.2f)
	{
		CaptureShowcaseShot(2);
		ScreenshotStep = 5;
		ScreenshotTimer = 0.f;
	}
	else if (ScreenshotStep == 5 && ScreenshotTimer > 2.2f)
	{
		FPlatformMisc::RequestExit(false);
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
