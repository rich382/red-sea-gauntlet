#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RSGOceanActor.generated.h"

class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UCLASS()
class REDSEAGAUNTLET_API ARSGOceanActor : public AActor
{
	GENERATED_BODY()

public:
	ARSGOceanActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	float SampleHeight(float X, float Y, FVector* OutNormal = nullptr) const;
	void Follow(const FVector& WorldLocation);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Coast;
	UPROPERTY() float WaveScale = 1.f;
	UPROPERTY() float TimeSeconds = 0.f;

private:
	void BuildGrid();
	void PushVessels(const FVector& CamLoc);

	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> OceanMid;
	static constexpr int32 MaxVessels = 8;
};
