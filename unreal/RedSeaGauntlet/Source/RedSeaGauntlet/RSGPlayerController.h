#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "RSGPlayerController.generated.h"

UCLASS()
class REDSEAGAUNTLET_API ARSGPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ARSGPlayerController();
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	void OnConfirm();
	void OnCaptain();
	void OnPirate();
	void OnPause();
	void OnSave();
	void OnLoad();
	void OnArmoryUp();
	void OnArmoryDown();
	void OnBuy();
	void OnRepair();
	void OnDrill();
	void OnAbandon();
	void OnChoiceThree();
	void Choose(int32 Option);
	void SetDeckInput(bool bDeck);
};
