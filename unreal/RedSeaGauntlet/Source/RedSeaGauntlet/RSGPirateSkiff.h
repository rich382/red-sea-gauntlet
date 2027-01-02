#pragma once

#include "CoreMinimal.h"
#include "RSGVesselPawn.h"
#include "RSGTypes.h"
#include "RSGPirateSkiff.generated.h"

class ARSGCaptainShip;

UCLASS()
class REDSEAGAUNTLET_API ARSGPirateSkiff : public ARSGVesselPawn
{
	GENERATED_BODY()

public:
	ARSGPirateSkiff();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	void ConfigureFromCareer(const FRGCareer& Career);
	void ConfigureAI(float InHealth, float InDamage, float Interval);
	void StartFire();
	void StopFire();
	void FireRpg();
	void ApplyKnockback(const FVector& Impulse);
	void Disrupt(float Seconds);
	void SetTargetShip(ARSGCaptainShip* Ship);
	virtual void TickVesselFx(float DeltaSeconds) override;
	virtual void OnVesselDestroyed() override;
	void FireAtShipFx();
	void AimGun(const FVector& Target);

	int32 GunnerIdx = INDEX_NONE;
	int32 RifleIdx = INDEX_NONE;
	float SlowFactor = 1.f;
	float CaptureTime = 12.f;
	bool bWingman = false;
	bool bEscort = false; // friendly to the prize ship, can't be targeted
	bool bPatrol = false;
	void MakeEscort(ARSGCaptainShip* Ship, float Offset, float Damage);
	void MakePatrol();
	bool bBoarder = false;
	bool bLatched = false;
	bool bMoored = false;
	float LatchSide = 1.f;
	float LatchX = -300.f;
	float RelatchDelay = 0.f;
	float WingOffset = 0.f;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BowGun;

	UPROPERTY() FRGPirateStats Stats;
	UPROPERTY() bool bIsAI = false;
	UPROPERTY() bool bFiring = false;
	UPROPERTY() float FireCooldown = 0.f;
	UPROPERTY() float RpgCooldown = 0.f;
	UPROPERTY() float DisruptTime = 0.f;
	UPROPERTY() float CaptureProgress = 0.f;
	UPROPERTY() float AIDamage = 5.f;
	UPROPERTY() float AIFireInterval = 1.7f;
	UPROPERTY() TWeakObjectPtr<ARSGCaptainShip> TargetShip;
};
