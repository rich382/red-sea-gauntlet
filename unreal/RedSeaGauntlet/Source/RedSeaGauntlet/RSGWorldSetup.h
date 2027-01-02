#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RSGWorldSetup.generated.h"

class ARSGOceanActor;

UCLASS()
class REDSEAGAUNTLET_API URSGWorldSetup : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="RedSea")
	static ARSGOceanActor* EnsureMaritimeWorld(UWorld* World);
};
