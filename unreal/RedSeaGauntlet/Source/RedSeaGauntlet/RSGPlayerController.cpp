#include "RSGPlayerController.h"
#include "RSGGameInstance.h"
#include "RSGGameMode.h"
#include "RSGTypes.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"

ARSGPlayerController::ARSGPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;
}

void ARSGPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetDeckInput(false);
}

void ARSGPlayerController::SetDeckInput(bool bDeck)
{
	bShowMouseCursor = !bDeck;
	bEnableClickEvents = !bDeck;
	if (bDeck)
	{
		FInputModeGameOnly Mode;
		Mode.SetConsumeCaptureMouseDown(false);
		SetInputMode(Mode);
		return;
	}
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);
}

void ARSGPlayerController::OnDrill()
{
	URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance());
	ARSGGameMode* GM = Cast<ARSGGameMode>(GetWorld()->GetAuthGameMode());
	if (GI && GM && GI->Flow == ERSGFlow::Armory && GI->Career.Role == ERSGRole::Captain) GM->StartDrill();
}

void ARSGPlayerController::OnAbandon()
{
	URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance());
	ARSGGameMode* GM = Cast<ARSGGameMode>(GetWorld()->GetAuthGameMode());
	if (GI && GM && GI->Flow == ERSGFlow::Paused && GM->IsOnDeck()) GM->AbandonDeck();
}

void ARSGPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindAction(TEXT("Confirm"), IE_Pressed, this, &ARSGPlayerController::OnConfirm);
	// these keys are shared with the deck fight, which polls them directly
	InputComponent->BindAction(TEXT("CaptainMode"), IE_Pressed, this, &ARSGPlayerController::OnCaptain).bConsumeInput = false;
	InputComponent->BindAction(TEXT("PirateMode"), IE_Pressed, this, &ARSGPlayerController::OnPirate).bConsumeInput = false;
	InputComponent->BindAction(TEXT("Pause"), IE_Pressed, this, &ARSGPlayerController::OnPause).bExecuteWhenPaused = true;
	InputComponent->BindKey(EKeys::P, IE_Pressed, this, &ARSGPlayerController::OnPause).bExecuteWhenPaused = true;
	InputComponent->BindKey(EKeys::BackSpace, IE_Pressed, this, &ARSGPlayerController::OnAbandon).bExecuteWhenPaused = true;
	InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ARSGPlayerController::OnChoiceThree).bConsumeInput = false;
	InputComponent->BindKey(EKeys::G, IE_Pressed, this, &ARSGPlayerController::OnDrill).bConsumeInput = false;
	InputComponent->BindAction(TEXT("SaveGame"), IE_Pressed, this, &ARSGPlayerController::OnSave);
	InputComponent->BindAction(TEXT("LoadGame"), IE_Pressed, this, &ARSGPlayerController::OnLoad);
	InputComponent->BindKey(EKeys::Up, IE_Pressed, this, &ARSGPlayerController::OnArmoryUp).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Down, IE_Pressed, this, &ARSGPlayerController::OnArmoryDown).bConsumeInput = false;
	InputComponent->BindKey(EKeys::B, IE_Pressed, this, &ARSGPlayerController::OnBuy);
	InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ARSGPlayerController::OnRepair).bConsumeInput = false;
}

void ARSGPlayerController::OnConfirm()
{
	URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance());
	ARSGGameMode* GM = Cast<ARSGGameMode>(GetWorld()->GetAuthGameMode());
	if (!GI || !GM)
	{
		return;
	}
	if (GI->Flow == ERSGFlow::Title)
	{
		GI->StartCareer(ERSGRole::Captain);
	}
	else if (GI->Flow == ERSGFlow::Armory)
	{
		GM->StartMission();
	}
	else if (GI->Flow == ERSGFlow::Result)
	{
		GM->ReturnToArmory();
	}
}

void ARSGPlayerController::Choose(int32 Option)
{
	URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance());
	// brief lockout so a key still being pressed from the deck fight can't decide for you
	if (!GI || GI->Flow != ERSGFlow::Captured || GI->CapturedClock < 1.f) return;
	if (Option == 1) GI->PayRansom();
	else if (Option == 3) GI->AbandonShip();
	else
	{
		GI->bConfirmAbandon = false;
		GI->StatusLine = TEXT("No elite crew is available yet.");
	}
}

void ARSGPlayerController::OnChoiceThree() { Choose(3); }

void ARSGPlayerController::OnCaptain()
{
	Choose(1);
	if (URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance()))
	{
		if (GI->Flow == ERSGFlow::Title)
		{
			GI->StartCareer(ERSGRole::Captain);
		}
	}
}

void ARSGPlayerController::OnPirate()
{
	Choose(2);
	if (URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance()))
	{
		if (GI->Flow == ERSGFlow::Title)
		{
			GI->StartCareer(ERSGRole::Pirate);
		}
	}
}

void ARSGPlayerController::OnPause()
{
	if (ARSGGameMode* GM = Cast<ARSGGameMode>(GetWorld()->GetAuthGameMode()))
	{
		GM->TogglePause();
	}
}

void ARSGPlayerController::OnSave()
{
	if (URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance()))
	{
		GI->SaveCareer(1);
	}
}

void ARSGPlayerController::OnLoad()
{
	if (URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance()))
	{
		ARSGGameMode* GM = Cast<ARSGGameMode>(GetWorld()->GetAuthGameMode());
		if (GM && GM->DeckPhase != 0) return;
		if (GI->LoadCareer(1) && GM) { const FString Msg = GI->StatusLine; GM->ReturnToArmory(); GI->StatusLine = Msg; }
	}
}

void ARSGPlayerController::OnArmoryUp()
{
	if (URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance()))
	{
		GI->ArmoryCursor = FMath::Max(0, GI->ArmoryCursor - 1);
	}
}

void ARSGPlayerController::OnArmoryDown()
{
	if (URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance()))
	{
		GI->ArmoryCursor = FMath::Min(GI->CurrentUpgrades().Num() - 1, GI->ArmoryCursor + 1);
	}
}

void ARSGPlayerController::OnBuy()
{
	if (URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance()))
	{
		if (GI->Flow == ERSGFlow::Armory)
		{
			GI->BuyHighlightedUpgrade();
		}
	}
}

void ARSGPlayerController::OnRepair()
{
	if (URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance()))
	{
		if (GI->Flow == ERSGFlow::Armory)
		{
			GI->RepairHull();
		}
	}
}
