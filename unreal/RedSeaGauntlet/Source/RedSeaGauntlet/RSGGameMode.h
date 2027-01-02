#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RSGTypes.h"
#include "RSGGameMode.generated.h"

class ARSGOceanActor;
class ARSGCaptainShip;
class ARSGPirateSkiff;
class URSGGameInstance;
class ACameraActor;

UCLASS()
class REDSEAGAUNTLET_API ARSGGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARSGGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void StartMission();
	void ReturnToArmory();
	void TogglePause();

	UPROPERTY() TObjectPtr<ARSGOceanActor> Ocean;
	UPROPERTY() TObjectPtr<ARSGCaptainShip> PlayerShip;
	UPROPERTY() TObjectPtr<ARSGPirateSkiff> PlayerSkiff;
	UPROPERTY() TObjectPtr<ARSGCaptainShip> TargetShip;
	UPROPERTY() TArray<TObjectPtr<ARSGPirateSkiff>> EnemySkiffs;
	UPROPERTY() FRGContract ActiveContract;
	UPROPERTY() int32 NextWave = 0;
	UPROPERTY() float MissionTime = 0.f;
	UPROPERTY() FString Callout;
	UPROPERTY() float CalloutTime = 0.f;

	void CaptureShowcaseShot(int32 Index);

private:
	URSGGameInstance* GI() const;
	void SpawnShowcase();
	void SpawnCaptainMission();
	void SpawnPirateMission();
	void SpawnWave(int32 Count);
	void TickCaptainMission(float Dt);
	void TickPirateMission(float Dt);
	void TickScreenshot(float Dt);
	void ClearMissionActors();

	void StageShot(int32 Index);
	void UpdateShotCamera();
	UPROPERTY() TObjectPtr<ACameraActor> ShotCam;
	bool bShotTaken = false;
	float ShotFxClock = 0.f;
	int32 ShotStage = 0;
	float ScreenshotTimer = 0.f;
	int32 ScreenshotStep = 0;
	bool bShowcaseSpawned = false;
};
