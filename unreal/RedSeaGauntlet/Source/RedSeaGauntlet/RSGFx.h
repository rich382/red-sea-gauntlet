#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RSGFx.generated.h"

class UProceduralMeshComponent;
class UPointLightComponent;

struct FRSGParticle
{
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	FLinearColor Color = FLinearColor::White;
	float Age = 0.f, Life = 1.f;
	float Size0 = 50.f, Size1 = 100.f;
	float Drag = 0.f, Gravity = 0.f;
	float Rot = 0.f, Spin = 0.f;
	float Shape = 0.f, Gain = 1.f;
	float Stretch = 0.f;   // >0: velocity-aligned streak of this length
	float Trail = 0.f;     // >0: emit smoke every Trail seconds
	float TrailClock = 0.f;
	int32 OnDeath = 0;     // 1 sparks, 2 splash, 3 explosion
	bool bGlow = false;
};

UCLASS()
class REDSEAGAUNTLET_API ARSGFx : public AActor
{
	GENERATED_BODY()

public:
	ARSGFx();
	static ARSGFx* Get(UWorld* World);
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void Tracer(const FVector& From, const FVector& To, bool bHit, float Scale = 1.f);
	void Rocket(const FVector& From, const FVector& To);
	void Splash(const FVector& At, float Scale = 1.f);
	void Sparks(const FVector& At, float Scale = 1.f);
	void Explosion(const FVector& At, float Scale = 1.f);
	void Smoke(const FVector& At, float Scale, float Darkness);
	void Spray(const FVector& At, const FVector& Vel, float Scale = 1.f);
	void WaterJet(const FVector& From, const FVector& To);
	void Flares(const FVector& From);
	void ClearAll();

private:
	struct FJet { FVector From, To; float Left; float Clock; };
	struct FFlash { FVector Pos; FLinearColor Color; float Intensity, Radius, Age, Life; };

	FRSGParticle& Add(bool bGlow, const FVector& Pos, const FVector& Vel, float Life, float S0, float S1, const FLinearColor& C);
	void Flash(const FVector& At, const FLinearColor& C, float Intensity, float Radius, float Life);
	void BuildSection(int32 Section, bool bGlow, const FVector& Cam, const FVector& Right, const FVector& Up);

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	TArray<FRSGParticle> Parts;
	TArray<FJet> Jets;
	TArray<FFlash> Flashes;
};
