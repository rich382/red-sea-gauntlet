#include "RSGCaptainShip.h"
#include "RSGPirateSkiff.h"
#include "RSGGameInstance.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "RSGFx.h"
#include "Engine/World.h"

ARSGCaptainShip::ARSGCaptainShip()
{
	Collision->SetBoxExtent(FVector(3000.f, 500.f, 600.f));
	HullHalfLength = 3250.f;
	HullHalfWidth = 520.f;
	WaveResponse = 0.35f;
	WaveDamping = 1.2f;
	CameraBoom->TargetArmLength = 6200.f;
	CameraBoom->SetRelativeLocation(FVector(600.f, 0.f, 1500.f));
	TurretMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TurretMesh"));
	TurretMesh->SetupAttachment(Collision);
	TurretMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TurretMesh->SetRelativeLocation(FVector(50.f, 250.f, 395.f));
	WaterCannonMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WaterCannonMesh"));
	WaterCannonMesh->SetupAttachment(Collision);
	WaterCannonMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WaterCannonMesh->SetRelativeLocation(FVector(1880.f, -280.f, 262.f));
	WaterCannonMesh->SetRelativeScale3D(FVector(1.4f));
	MaxSpeed = 1400.f;
	TurnRate = 28.f;
}

void ARSGCaptainShip::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Ship = LoadHeroMesh(TEXT("/Game/Gfx/Mesh/SM_Ship2_F.SM_Ship2_F")))
	{
		HullMesh->SetStaticMesh(Ship);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("RSG-GFX missing SM_Ship2_F"));
		TintFallback(FLinearColor(0.12f, 0.22f, 0.38f));
		HullMesh->SetRelativeScale3D(FVector(44.f, 12.f, 10.f));
	}
	if (UStaticMesh* Turret = LoadHeroMesh(TEXT("/Game/Gfx/Mesh/SM_Gun2_F.SM_Gun2_F")))
	{
		TurretMesh->SetStaticMesh(Turret);
		TurretMesh->SetRelativeScale3D(FVector(1.3f));
	}
	if (UStaticMesh* Cannon = LoadHeroMesh(TEXT("/Game/Gfx/Mesh/SM_Cannon2_F.SM_Cannon2_F")))
	{
		WaterCannonMesh->SetStaticMesh(Cannon);
	}
}

void ARSGCaptainShip::TickVesselFx(float DeltaSeconds)
{
	FxClock += DeltaSeconds;
	const float Hurt = 1.f - Health / FMath::Max(1.f, MaxHealth);
	const float Interval = Hurt > 0.4f ? 0.12f : 0.3f;
	if (FxClock < Interval) return;
	FxClock = 0.f;
	ARSGFx* Fx = ARSGFx::Get(GetWorld());
	if (!Fx) return;
	Fx->Smoke(HullPoint(FVector(-2640.f, 0.f, 1880.f)), 0.9f, 0.35f);
	if (Hurt > 0.4f || bDead)
	{
		Fx->Smoke(HullPoint(FVector(-600.f, 150.f, 450.f)), 1.6f, Hurt > 0.7f || bDead ? 1.f : 0.7f);
	}
	if (bDead)
	{
		Fx->Smoke(HullPoint(FVector(1200.f, -200.f, 450.f)), 1.8f, 1.f);
	}
	else if (Speed > 400.f)
	{
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			const FVector Out = GetActorRightVector() * (Side * 350.f) + GetActorForwardVector() * Speed * 0.9f + FVector(0, 0, 160);
			Fx->Spray(HullPoint(FVector(2900.f, Side * 200.f, 30.f)), Out, 1.6f);
		}
	}
}

void ARSGCaptainShip::OnVesselDestroyed()
{
	if (ARSGFx* Fx = ARSGFx::Get(GetWorld()))
	{
		Fx->Explosion(HullPoint(FVector(-600.f, 150.f, 600.f)), 2.2f);
		Fx->Explosion(HullPoint(FVector(1200.f, -200.f, 600.f)), 1.6f);
	}
}

void ARSGCaptainShip::FireShotFx(const FVector& Target, bool bForceHit)
{
	const FVector Start = TurretMesh->GetComponentLocation();
	FVector Dir = (Target - Start).GetSafeNormal();
	if (Dir.IsNearlyZero()) return;
	TurretMesh->SetWorldRotation(FRotator(0.f, Dir.Rotation().Yaw, 0.f));
	const FVector Muzzle = TurretMesh->GetComponentTransform().TransformPosition(FVector(165.f, 0.f, 79.f));
	ARSGFx* Fx = ARSGFx::Get(GetWorld());
	if (!Fx) return;
	Dir = (Target - Muzzle).GetSafeNormal();
	FVector End = Target;
	if (!bForceHit)
	{
		End = Muzzle + Dir * 18000.f;
		if (Dir.Z < -0.001f)
		{
			const float T = (float)(-Muzzle.Z / Dir.Z);
			if (T < 18000.f) End = Muzzle + Dir * T;
		}
	}
	End += FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 0.f);
	Fx->Tracer(Muzzle, End, bForceHit, 1.3f);
}

void ARSGCaptainShip::ConfigureFromCareer(const FRGCareer& Career)
{
	Stats = RSG::ComputeCaptain(Career);
	MaxHealth = Health = Career.HullHp > 1.f ? Career.HullHp : Stats.MaxHp;
	MaxHealth = Stats.MaxHp;
	MaxSpeed = Stats.MaxSpeed;
	TurnRate = Stats.TurnRate;
	FlaresLeft = Stats.FlareCharges;
}

void ARSGCaptainShip::StartFire() { bFiring = true; }
void ARSGCaptainShip::StopFire() { bFiring = false; }

void ARSGCaptainShip::FireWaterCannon()
{
	if (WaterCooldown > 0.f || Stats.WaterForce <= 0.f)
	{
		return;
	}
	WaterCooldown = Stats.WaterCooldown;
	TArray<AActor*> Skiffs;
	UGameplayStatics::GetAllActorsOfClass(this, ARSGPirateSkiff::StaticClass(), Skiffs);
	const FVector Origin = GetActorLocation() + FVector(0.f, 0.f, 400.f);
	ARSGFx* Fx = ARSGFx::Get(GetWorld());
	const FVector Nozzle = WaterCannonMesh->GetComponentLocation() + FVector(0, 0, 150);
	int32 JetsFired = 0;
	for (AActor* Actor : Skiffs)
	{
		ARSGPirateSkiff* Skiff = Cast<ARSGPirateSkiff>(Actor);
		if (!Skiff || Skiff->bDead || Skiff->bPlayerControlledVessel)
		{
			continue;
		}
		const FVector To = Skiff->GetActorLocation() - Origin;
		if (To.Size() <= Stats.WaterRange)
		{
			if (Fx && JetsFired < 3)
			{
				if (JetsFired == 0) WaterCannonMesh->SetWorldRotation(FRotator(0.f, (Skiff->GetActorLocation() - Nozzle).Rotation().Yaw, 0.f));
				Fx->WaterJet(Nozzle, Skiff->GetActorLocation());
				++JetsFired;
			}
			Skiff->ApplyKnockback(To.GetSafeNormal() * Stats.WaterForce);
			Skiff->ApplyDamage(8.f);
		}
	}
	if (Fx && JetsFired == 0)
	{
		WaterCannonMesh->SetWorldRotation(FRotator(0.f, GetActorRotation().Yaw - 60.f, 0.f));
		Fx->WaterJet(Nozzle, HullPoint(FVector(3500.f, -3500.f, 0.f)));
	}
}

void ARSGCaptainShip::FireFlares()
{
	if (FlareCooldown > 0.f || FlaresLeft <= 0)
	{
		return;
	}
	--FlaresLeft;
	FlareCooldown = Stats.FlareCooldown;
	TArray<AActor*> Skiffs;
	UGameplayStatics::GetAllActorsOfClass(this, ARSGPirateSkiff::StaticClass(), Skiffs);
	for (AActor* Actor : Skiffs)
	{
		if (ARSGPirateSkiff* Skiff = Cast<ARSGPirateSkiff>(Actor))
		{
			if (FVector::Dist(Skiff->GetActorLocation(), GetActorLocation()) < Stats.FlareRadius)
			{
				Skiff->Disrupt(2.4f);
			}
		}
	}
	if (ARSGFx* Fx = ARSGFx::Get(GetWorld())) Fx->Flares(HullPoint(FVector(-1800.f, 0.f, 1500.f)));
}

void ARSGCaptainShip::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	PlayerInputComponent->BindAction(TEXT("Fire"), IE_Pressed, this, &ARSGCaptainShip::StartFire);
	PlayerInputComponent->BindAction(TEXT("Fire"), IE_Released, this, &ARSGCaptainShip::StopFire);
	PlayerInputComponent->BindAction(TEXT("Secondary"), IE_Pressed, this, &ARSGCaptainShip::FireWaterCannon);
	PlayerInputComponent->BindAction(TEXT("Flares"), IE_Pressed, this, &ARSGCaptainShip::FireFlares);
}

void ARSGCaptainShip::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	DistanceTravelled += FMath::Max(0.f, Speed) * DeltaSeconds;
	FireCooldown = FMath::Max(0.f, FireCooldown - DeltaSeconds);
	WaterCooldown = FMath::Max(0.f, WaterCooldown - DeltaSeconds);
	FlareCooldown = FMath::Max(0.f, FlareCooldown - DeltaSeconds);

	const FVector ToAim = (AimPoint - TurretMesh->GetComponentLocation()).GetSafeNormal();
	if (!ToAim.IsNearlyZero())
	{
		TurretMesh->SetWorldRotation(FRotator(0.f, ToAim.Rotation().Yaw, 0.f));
	}

	if (bFiring && FireCooldown <= 0.f && bPlayerControlledVessel)
	{
		FireCooldown = 1.f / FMath::Max(1.f, Stats.TurretFireRate);
		const FVector Start = TurretMesh->GetComponentLocation();
		const FVector End = Start + (AimPoint - Start).GetSafeNormal() * 18000.f;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(RSGTurret), true, this);
		GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Pawn, Params);
		FireShotFx(Hit.bBlockingHit ? FVector(Hit.ImpactPoint) : AimPoint, Hit.bBlockingHit);
		if (ARSGPirateSkiff* Skiff = Cast<ARSGPirateSkiff>(Hit.GetActor()))
		{
			Skiff->ApplyDamage(Stats.TurretDamage);
			if (Skiff->bDead)
			{
				++SkiffsDefeated;
			}
		}
	}

	if (const URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance()))
	{
		if (GI->bScreenshotRun)
		{
			return;
		}
	}

	TArray<AActor*> Skiffs;
	UGameplayStatics::GetAllActorsOfClass(this, ARSGPirateSkiff::StaticClass(), Skiffs);
	float Threat = 0.f;
	for (AActor* Actor : Skiffs)
	{
		ARSGPirateSkiff* Skiff = Cast<ARSGPirateSkiff>(Actor);
		if (!Skiff || Skiff->bDead || Skiff->bPlayerControlledVessel)
		{
			continue;
		}
		const float Dist = FVector::Dist(Skiff->GetActorLocation(), GetActorLocation());
		if (Dist < 2800.f)
		{
			Threat += 18.f * DeltaSeconds * (Stats.WireLevel > 0 ? 0.7f : 1.f);
			ApplyDamage(6.f * DeltaSeconds);
		}
	}
	BoardingThreat = FMath::Clamp(BoardingThreat + Threat - 8.f * DeltaSeconds, 0.f, 100.f);
	if (BoardingThreat >= 100.f)
	{
		ApplyDamage(40.f);
		BoardingThreat = 35.f;
	}
}
