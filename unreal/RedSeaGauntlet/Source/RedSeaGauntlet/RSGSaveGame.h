#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "RSGTypes.h"
#include "RSGSaveGame.generated.h"

UCLASS()
class REDSEAGAUNTLET_API URSGSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() FRGCareer Career;
	UPROPERTY() FString SavedAt;
};
