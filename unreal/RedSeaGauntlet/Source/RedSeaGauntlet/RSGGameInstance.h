#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "RSGTypes.h"
#include "RSGGameInstance.generated.h"

UCLASS()
class REDSEAGAUNTLET_API URSGGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;

	UPROPERTY() FRGCareer Career;
	UPROPERTY() ERSGFlow Flow = ERSGFlow::Title;
	UPROPERTY() int32 ContractIndex = 0;
	UPROPERTY() int32 ArmoryCursor = 0;
	UPROPERTY() FString StatusLine;
	UPROPERTY() bool bVictory = false;
	UPROPERTY() FString ResultText;
	UPROPERTY() int32 LastPayout = 0;
	UPROPERTY() bool bScreenshotRun = false;
	bool bDeckTest = false;
	bool bCareerTest = false;
	bool bPrizeTest = false;
	bool bNoSalvage = false;
	FString ResultNote;
	bool bConfirmAbandon = false;
	float CapturedClock = 0.f;
	int32 DeckBonus = 0;

	void StartCareer(ERSGRole Role);
	bool SaveCareer(int32 Slot = 0);
	bool LoadCareer(int32 Slot = 0);
	bool BuyHighlightedUpgrade();
	bool RepairHull();
	int32 RepairCost() const;
	FRGContract CurrentContract() const;
	const TArray<FRGUpgradeDef>& CurrentUpgrades() const;
	void CaptureShip(float RemainingHp, const FString& Reason);
	bool PayRansom();
	bool AbandonShip();
	void ApplyMissionResult(bool bWon, float RemainingHp, int32 SkiffsDefeated, const FString& Reason);
};
