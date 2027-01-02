#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "RSGVesselPawn.generated.h"

class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UBoxComponent;
class ARSGOceanActor;

struct FRSGCrew
{
	UStaticMeshComponent* Comp = nullptr;
	FVector Base = FVector::ZeroVector;
	float RestYaw = 0.f, Yaw = 0.f, WantYaw = 0.f, Limit = 180.f, Phase = 0.f, Sway = 1.f, MuzzleScale = 1.f;
	bool bAims = false;
};

UCLASS()
class REDSEAGAUNTLET_API ARSGVesselPawn : public APawn
{
	GENERATED_BODY()

public:
	ARSGVesselPawn();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	void ApplyWaveMotion(float DeltaSeconds);
	void ApplyDamage(float Amount);
	UStaticMesh* LoadHeroMesh(const TCHAR* Path) const;
	void TintFallback(const FLinearColor& Color);
	void ApplyHeroMaterials(UStaticMeshComponent* MeshComp) const;
	void AlignHeroMesh(UStaticMeshComponent* MeshComp) const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Collision;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> HullMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY() float Health = 220.f;
	UPROPERTY() float MaxHealth = 220.f;
	UPROPERTY() float Throttle = 0.f;
	UPROPERTY() float Steer = 0.f;
	UPROPERTY() float Speed = 0.f;
	UPROPERTY() float MaxSpeed = 1400.f;
	UPROPERTY() float TurnRate = 28.f;
	UPROPERTY() float Accel = 420.f;
	UPROPERTY() bool bPlayerControlledVessel = false;
	UPROPERTY() bool bDead = false;
	UPROPERTY() FVector AimPoint = FVector::ZeroVector;

	// Visual hull description (cm)
	float HullHalfLength = 3200.f;
	float HullHalfWidth = 520.f;
	float WaveResponse = 0.25f;
	float WaveDamping = 1.5f;
	float FxClock = 0.f;
	float SinkTime = 0.f;
	bool bOpenHull = false;
	bool bScripted = false;
	bool bDeathFxDone = false;
	float DamageReduction = 0.f;
	float ThrottleInput = 0.f;
	float BaseArmLength = 0.f;
	virtual void TickVesselFx(float DeltaSeconds) {}
	virtual void OnVesselDestroyed() {}
	FVector HullPoint(const FVector& Local) const;

	// Crew figures
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> CrewComps;
	TArray<FRSGCrew> Crew;
	int32 AddCrew(const TCHAR* MeshName, const FVector& At, float Yaw, bool bAims = false, float Limit = 180.f, float Sway = 1.f, float MuzzleScale = 1.f);
	void AimCrew(int32 Index, const FVector& Target);
	void AimAllCrew(const FVector& Target);
	FVector CrewMuzzle(int32 Index) const;
	void HideCrew();

	void InputThrottle(float V);
	void InputSteer(float V);
	void InputLookYaw(float V);
	void InputLookPitch(float V);

protected:
	TWeakObjectPtr<ARSGOceanActor> Ocean;
	float CameraYaw = 0.f;
	float CameraPitch = -12.f;
};
