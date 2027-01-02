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
class ARSGDeckFight;
class ARSGVesselPawn;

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

	// ---- on-deck boarding fight (RSGGameModeDeck.cpp) ----
	void StartDrill();
	void AbandonDeck();
	bool IsOnDeck() const { return DeckPhase >= 2; }
	UPROPERTY() TObjectPtr<ARSGDeckFight> DeckFight;
	int32 DeckPhase = 0; // 0 none, 1 warning, 2 fighting, 3 leaving
	float DeckClock = 0.f;
	float DeckFade = 0.f;
	bool bDrill = false;
	int32 DeckFights = 0;

	// ---- comeback jobs (RSGGameModeCareer.cpp) ----
	int32 RaidersLeft() const;
	int32 RaidersTotal() const;
	float JobProgress() const;
	// ---- pirate prize run (RSGGameModePrize.cpp) ----
	bool bPrizeRun = false;
	FVector Anchorage = FVector::ZeroVector;
	float AnchorageRadius = 6000.f;
	float PrizeRunLength = 1.f;
	float PrizeClock = 0.f;
	float PrizeLimit = 0.f;
	float PrizeDistance() const;
	float PrizeCondition() const;
	int32 PrizeValue() const;
	int32 PrizeWaves() const;
	const TArray<TObjectPtr<ARSGPirateSkiff>>& Escorts() const { return MooredSkiffs; }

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

	void SetupJob();
	void SpawnJobWave(int32 Count);
	void TickJob(float Dt);
	void TickCareerTest(float Dt);
	void BeginPrizeRun();
	void SpawnPatrol(int32 Count, bool bRecovery);
	void EndPrizeRun(bool bWon, const TCHAR* Why);
	void TickPrizeRun(float Dt);
	void TickPrizeTest(float Dt);
	float PrizeCaptureCondition = 1.f, PrizeStartHealth = 0.f, PrizeSkiffHealth = 0.f, PrizeBeacon = 0.f;
	int32 CareerMark = 0;

	void SpawnBoarder();
	void BeginBoarding();
	void TickDeck(float Dt);
	void EnterDeck();
	void LeaveDeck();
	void ClearDeck();
	void SetVesselParked(ARSGVesselPawn* V, bool bParked);
	void TickDeckTest(float Dt);
	void StageDeckShot(int32 Index);
	void DeckShot(const TCHAR* Name);
	void DeckCheck(bool bOk, const TCHAR* What);
	UPROPERTY() TArray<TObjectPtr<ARSGPirateSkiff>> MooredSkiffs;
	TArray<TWeakObjectPtr<ARSGVesselPawn>> ParkedVessels;
	bool bDeckAssets = false;
	bool bBoarderSent = false;
	float DeckSensitivity = 1.f;
	float SavedHealth = 0.f;
	int32 DeckResult = 0;
	FString DeckSummary;
	int32 TestStep = 0, TestFails = 0, TestShot = 0;
	float TestClock = 0.f, TestFx = 0.f;
	bool bTestTaken = false;
	int32 TestInput = 0;
	float TestMark = 0.f;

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
