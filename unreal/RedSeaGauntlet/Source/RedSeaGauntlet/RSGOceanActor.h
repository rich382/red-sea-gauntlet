#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RSGOceanActor.generated.h"

class UProceduralMeshComponent;

USTRUCT()
struct FRGWave
{
	GENERATED_BODY()

	FVector2D Dir = FVector2D(1.f, 0.f);
	float Steepness = 0.08f;
	float Wavelength = 6400.f;
	float Speed = 1.f;
};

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
	UPROPERTY() float WaveScale = 1.f;
	UPROPERTY() float TimeSeconds = 0.f;

private:
	void BuildGrid();
	void Displace();

	TArray<FRGWave> Waves;
	TArray<FVector> RestPositions;
	TArray<FVector> Vertices;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<int32> Indices;
	TArray<FLinearColor> Colors;
	int32 GridRes = 220;
	float GridSize = 140000.f;
};
