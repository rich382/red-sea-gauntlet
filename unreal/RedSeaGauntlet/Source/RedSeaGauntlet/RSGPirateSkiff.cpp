#include "RSGPirateSkiff.h"
#include "RSGCaptainShip.h"
#include "RSGGameInstance.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"

ARSGPirateSkiff::ARSGPirateSkiff()
{
	Collision->SetBoxExtent(FVector(420.f, 140.f, 90.f));
	CameraBoom->TargetArmLength = 1800.f;
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 280.f));
	MaxSpeed = 2400.f;
	TurnRate = 78.f;
	Accel = 900.f;
	MaxHealth = Health = 110.f;
}

void ARSGPirateSkiff::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Skiff = LoadHeroMesh(TEXT("/Game/Meshes/SM_PirateSkiff.SM_PirateSkiff")))
	{
		HullMesh->SetStaticMesh(Skiff);
		HullMesh->SetRelativeLocation(FVector(0.f, 0.f, -40.f));
		AlignHeroMesh(HullMesh);
		ApplyHeroMaterials(HullMesh);
	}
	else
	{
		TintFallback(FLinearColor(0.55f, 0.62f, 0.58f));
		HullMesh->SetRelativeScale3D(FVector(8.f, 2.4f, 1.4f));
	}
}

void ARSGPirateSkiff::ConfigureFromCareer(const FRGCareer& Career)
{
	Stats = RSG::ComputePirate(Career);
	MaxHealth = Stats.MaxHp;
	Health = Career.HullHp > 1.f ? Career.HullHp : Stats.MaxHp;
	MaxSpeed = Stats.MaxSpeed;
	TurnRate = Stats.TurnRate;
}

void ARSGPirateSkiff::ConfigureAI(float InHealth, float InDamage, float Interval)
{
	bIsAI = true;
	bPlayerControlledVessel = false;
	MaxHealth = Health = InHealth;
	AIDamage = InDamage;
	AIFireInterval = Interval;
	MaxSpeed = 2100.f;
	TurnRate = 64.f;
}

void ARSGPirateSkiff::SetTargetShip(ARSGCaptainShip* Ship)
{
	TargetShip = Ship;
}

void ARSGPirateSkiff::StartFire() { bFiring = true; }
void ARSGPirateSkiff::StopFire() { bFiring = false; }

void ARSGPirateSkiff::FireRpg()
{
	if (RpgCooldown > 0.f || Stats.RpgLevel <= 0 || !TargetShip.IsValid())
	{
		return;
	}
	RpgCooldown = Stats.RpgCooldown;
	TargetShip->ApplyDamage(Stats.RpgDamage);
	DrawDebugLine(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 80.f), TargetShip->GetActorLocation(), FColor::Red, false, 0.25f, 0, 10.f);
}

void ARSGPirateSkiff::ApplyKnockback(const FVector& Impulse)
{
	const float Resist = 1.f - Stats.KnockbackResist;
	AddActorWorldOffset(Impulse * Resist * 0.35f, true);
	Speed *= 0.45f;
}

void ARSGPirateSkiff::Disrupt(float Seconds)
{
	DisruptTime = FMath::Max(DisruptTime, Seconds);
}

void ARSGPirateSkiff::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	PlayerInputComponent->BindAction(TEXT("Fire"), IE_Pressed, this, &ARSGPirateSkiff::StartFire);
	PlayerInputComponent->BindAction(TEXT("Fire"), IE_Released, this, &ARSGPirateSkiff::StopFire);
	PlayerInputComponent->BindAction(TEXT("Secondary"), IE_Pressed, this, &ARSGPirateSkiff::FireRpg);
}

void ARSGPirateSkiff::Tick(float DeltaSeconds)
{
	if (const URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance()))
	{
		if (GI->bScreenshotRun && bIsAI)
		{
			Super::Tick(DeltaSeconds);
			return;
		}
	}

	if (bIsAI && TargetShip.IsValid() && !bDead)
	{
		const FVector ToShip = TargetShip->GetActorLocation() - GetActorLocation();
		const float Dist = ToShip.Size2D();
		const FRotator Desired = ToShip.Rotation();
		const FRotator Current = GetActorRotation();
		const float YawDelta = FMath::FindDeltaAngleDegrees(Current.Yaw, Desired.Yaw);
		Steer = FMath::Clamp(YawDelta / 35.f, -1.f, 1.f);
		Throttle = Dist > 2200.f ? 1.f : (Dist < 1400.f ? 0.35f : 0.7f);
		if (DisruptTime > 0.f)
		{
			Throttle *= 0.35f;
			Steer *= 0.4f;
		}
		FireCooldown -= DeltaSeconds;
		if (Dist < 9000.f && FireCooldown <= 0.f && DisruptTime <= 0.f)
		{
			FireCooldown = AIFireInterval;
			TargetShip->ApplyDamage(AIDamage);
			DrawDebugLine(GetWorld(), GetActorLocation(), TargetShip->GetActorLocation(), FColor(255, 80, 40), false, 0.08f, 0, 4.f);
		}
	}

	DisruptTime = FMath::Max(0.f, DisruptTime - DeltaSeconds);
	RpgCooldown = FMath::Max(0.f, RpgCooldown - DeltaSeconds);
	FireCooldown = FMath::Max(0.f, FireCooldown - DeltaSeconds);

	Super::Tick(DeltaSeconds);

	if (bPlayerControlledVessel && TargetShip.IsValid())
	{
		if (bFiring && FireCooldown <= 0.f)
		{
			FireCooldown = 1.f / FMath::Max(1.f, Stats.FireRate);
			const FVector Start = GetActorLocation() + FVector(0.f, 0.f, 90.f);
			DrawDebugLine(GetWorld(), Start, AimPoint, FColor(255, 220, 90), false, 0.05f, 0, 4.f);
			if (FVector::Dist(AimPoint, TargetShip->GetActorLocation()) < 1600.f || FVector::Dist(GetActorLocation(), TargetShip->GetActorLocation()) < 7000.f)
			{
				TargetShip->ApplyDamage(Stats.BulletDamage);
			}
		}

		const float Dist = FVector::Dist(GetActorLocation(), TargetShip->GetActorLocation());
		if (Dist < 1800.f)
		{
			CaptureProgress = FMath::Min(100.f, CaptureProgress + 100.f * DeltaSeconds / 12.f);
		}
		else
		{
			CaptureProgress = FMath::Max(0.f, CaptureProgress - 12.f * DeltaSeconds);
		}
	}
}
