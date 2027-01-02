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
	FVector Acc = FVector::ZeroVector;
	FLinearColor Color = FLinearColor::White;
	float Age = 0.f, Life = 1.f;   // negative Age = delayed start
	float Size0 = 50.f, Size1 = 100.f;
	float Aspect = 1.f;            // height / width
	float Drag = 0.f;
	float Rot = 0.f, Spin = 0.f;
	float Gain = 1.f;
	float Heat = 0.f, Cool = 1.f;  // fire temperature, seconds to cool
	float Erode0 = 0.f, Erode1 = 0.f, Soft = 1.f;
	float FadeIn = 0.1f, FadeOut = 0.6f;
	float DepthFade = 100.f;
	float Stretch = 0.f;           // >0: velocity-aligned streak of this length
	float Trail = 0.f;             // >0: emit a trail puff every Trail cm
	float TrailLeft = 0.f;
	float Flicker = 0.f;
	float MinPx = 0.f;             // minimum size as fraction of distance
	int32 Tile = 0;
	int32 TrailKind = 0;           // 0 white, 1 dark, 2 flare
	int32 OnDeath = 0;             // 1 sparks, 2 splash, 3 explosion, 4 small splash
	bool bGlow = false, bFlip = false, bFlat = false, bUpright = false, bDieInWater = false, bEase = true;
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
	void Explosion(const FVector& At, float Scale = 1.f, bool bOnWater = false);
	void Smoke(const FVector& At, float Scale, float Darkness);
	void Spray(const FVector& At, const FVector& Vel, float Scale = 1.f);
	void WaterJet(const FVector& From, const FVector& To, AActor* Source = nullptr, AActor* Target = nullptr);
	void Flares(const FVector& From, const FVector& Fwd = FVector::ForwardVector, const FVector& Inherit = FVector::ZeroVector);
	// close-range effects for the deck fight
	void GunShot(const FVector& From, const FVector& To, float Scale, bool bTracer, bool bFirstPerson);
	// Kind: 0 metal/wood, 1 body, 2 water
	void BulletHit(const FVector& At, const FVector& Normal, int32 Kind);
	void ClearAll();

	// camera shake impulse 0..1, consumed by the player's camera
	float Shake = 0.f;

private:
	struct FJet { FVector From, To, LocalFrom; TWeakObjectPtr<AActor> Source, Target; float Left; float Clock; float Age; };
	struct FFlash { FVector Pos; FLinearColor Color; float Intensity, Radius, Age, Life; };

	FRSGParticle& Add(bool bGlow, int32 Tile, const FVector& Pos, const FVector& Vel, float Life, float S0, float S1, const FLinearColor& C);
	FRSGParticle& Puff(const FVector& Pos, const FVector& Vel, float Life, float S0, float S1, const FLinearColor& C);
	FRSGParticle& Mist(const FVector& Pos, const FVector& Vel, float Life, float S0, float S1, float Alpha);
	void Flash(const FVector& At, const FLinearColor& C, float Intensity, float Radius, float Life);
	void EmitTrail(const FVector& Pos, const FVector& Vel, int32 Kind);
	void BuildSection(int32 Section, bool bGlow, const FVector& Cam, const FVector& Right, const FVector& Up);

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	TArray<FRSGParticle> Parts;
	TArray<FJet> Jets;
	TArray<FFlash> Flashes;
	float Clock = 0.f;
};
