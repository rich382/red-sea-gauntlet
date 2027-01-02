#pragma once

#include "CoreMinimal.h"
#include "RSGVesselPawn.h"
#include "RSGTypes.h"
#include "RSGCaptainShip.generated.h"

UCLASS()
class REDSEAGAUNTLET_API ARSGCaptainShip : public ARSGVesselPawn
{
	GENERATED_BODY()

public:
	ARSGCaptainShip();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	void ConfigureFromCareer(const FRGCareer& Career);
	void StartFire();
	void StopFire();
	void FireWaterCannon();
	void FireFlares();
	virtual void TickVesselFx(float DeltaSeconds) override;
	virtual void OnVesselDestroyed() override;
	void FireShotFx(const FVector& Target, bool bForceHit = false);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> TurretMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> WaterCannonMesh;
	UPROPERTY() FRGCaptainStats Stats;
	UPROPERTY() float FireCooldown = 0.f;
	UPROPERTY() float WaterCooldown = 0.f;
	UPROPERTY() float FlareCooldown = 0.f;
	UPROPERTY() int32 FlaresLeft = 2;
	UPROPERTY() bool bFiring = false;
	UPROPERTY() float DistanceTravelled = 0.f;
	UPROPERTY() float BoardingThreat = 0.f;
	UPROPERTY() int32 SkiffsDefeated = 0;
};
