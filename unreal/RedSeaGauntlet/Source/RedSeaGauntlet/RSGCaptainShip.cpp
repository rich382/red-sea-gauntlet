#include "RSGCaptainShip.h"
#include "RSGPirateSkiff.h"
#include "RSGGameInstance.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"

ARSGCaptainShip::ARSGCaptainShip()
{
	Collision->SetBoxExtent(FVector(2400.f, 680.f, 780.f));
	CameraBoom->TargetArmLength = 5200.f;
	TurretMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TurretMesh"));
	TurretMesh->SetupAttachment(Collision);
	TurretMesh->SetRelativeLocation(FVector(1800.f, 0.f, 620.f));
	WaterCannonMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WaterCannonMesh"));
	WaterCannonMesh->SetupAttachment(Collision);
	WaterCannonMesh->SetRelativeLocation(FVector(400.f, 520.f, 540.f));
	MaxSpeed = 1400.f;
	TurnRate = 28.f;
}

void ARSGCaptainShip::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Ship = LoadHeroMesh(TEXT("/Game/Meshes/SM_CargoShip.SM_CargoShip")))
	{
		HullMesh->SetStaticMesh(Ship);
		HullMesh->SetRelativeScale3D(FVector(1.f));
		HullMesh->SetRelativeLocation(FVector(0.f, 0.f, -200.f));
		AlignHeroMesh(HullMesh);
		ApplyHeroMaterials(HullMesh);
	}
	else
	{
		TintFallback(FLinearColor(0.12f, 0.22f, 0.38f));
		HullMesh->SetRelativeScale3D(FVector(44.f, 12.f, 10.f));
	}

	if (UStaticMesh* Turret = LoadHeroMesh(TEXT("/Game/Meshes/SM_Turret50.SM_Turret50")))
	{
		TurretMesh->SetStaticMesh(Turret);
		ApplyHeroMaterials(TurretMesh);
	}
	else if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
	{
		TurretMesh->SetStaticMesh(Cyl);
		TurretMesh->SetRelativeScale3D(FVector(0.8f, 0.8f, 1.4f));
	}

	if (UStaticMesh* Cannon = LoadHeroMesh(TEXT("/Game/Meshes/SM_WaterCannon.SM_WaterCannon")))
	{
		WaterCannonMesh->SetStaticMesh(Cannon);
		ApplyHeroMaterials(WaterCannonMesh);
	}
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
			Skiff->ApplyKnockback(To.GetSafeNormal() * Stats.WaterForce);
			Skiff->ApplyDamage(8.f);
		}
	}
	DrawDebugSphere(GetWorld(), Origin + GetActorForwardVector() * 1800.f, 400.f, 12, FColor::Cyan, false, 0.35f);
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
	DrawDebugSphere(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 800.f), 280.f, 10, FColor::Orange, false, 0.8f);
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
		TurretMesh->SetWorldRotation(ToAim.Rotation());
	}

	if (bFiring && FireCooldown <= 0.f && bPlayerControlledVessel)
	{
		FireCooldown = 1.f / FMath::Max(1.f, Stats.TurretFireRate);
		const FVector Start = TurretMesh->GetComponentLocation();
		const FVector End = Start + (AimPoint - Start).GetSafeNormal() * 18000.f;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(RSGTurret), true, this);
		GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Pawn, Params);
		const URSGGameInstance* ShotGI = Cast<URSGGameInstance>(GetGameInstance());
		if (!ShotGI || !ShotGI->bScreenshotRun)
		{
			DrawDebugLine(GetWorld(), Start, Hit.bBlockingHit ? Hit.ImpactPoint : End, FColor(255, 210, 80), false, 0.06f, 0, 6.f);
		}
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
