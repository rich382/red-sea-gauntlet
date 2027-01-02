#include "RSGPirateSkiff.h"
#include "RSGCaptainShip.h"
#include "RSGGameInstance.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "RSGFx.h"
#include "Engine/World.h"

ARSGPirateSkiff::ARSGPirateSkiff()
{
	Collision->SetBoxExtent(FVector(340.f, 150.f, 90.f));
	HullHalfLength = 330.f;
	HullHalfWidth = 145.f;
	WaveResponse = 0.9f;
	WaveDamping = 5.f;
	bOpenHull = true;
	CameraBoom->TargetArmLength = 1500.f;
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 260.f));
	BowGun = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BowGun"));
	BowGun->SetupAttachment(Collision);
	BowGun->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BowGun->SetRelativeLocation(FVector(150.f, 0.f, 20.f));
	BowGun->SetRelativeScale3D(FVector(0.75f));
	MaxSpeed = 2400.f;
	TurnRate = 78.f;
	Accel = 900.f;
	MaxHealth = Health = 110.f;
}

void ARSGPirateSkiff::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Gun = LoadHeroMesh(TEXT("/Game/Gfx/Mesh/SM_Gun2_F.SM_Gun2_F")))
	{
		BowGun->SetStaticMesh(Gun);
	}
	if (UStaticMesh* Skiff = LoadHeroMesh(TEXT("/Game/Gfx/Mesh/SM_Skiff2_F.SM_Skiff2_F")))
	{
		HullMesh->SetStaticMesh(Skiff);
	}
	else
	{
		TintFallback(FLinearColor(0.55f, 0.62f, 0.58f));
		HullMesh->SetRelativeScale3D(FVector(8.f, 2.4f, 1.4f));
	}
}

void ARSGPirateSkiff::TickVesselFx(float DeltaSeconds)
{
	if (bDead)
	{
		if (IsHidden()) return;
		AddActorWorldOffset(FVector(0, 0, -25.f * DeltaSeconds));
		AddActorLocalRotation(FRotator(6.f * DeltaSeconds, 0.f, 8.f * DeltaSeconds));
		if (SinkTime > 9.f)
		{
			SetActorHiddenInGame(true);
			SetActorEnableCollision(false);
			return;
		}
	}
	FxClock += DeltaSeconds;
	if (FxClock < (bDead ? 0.1f : 0.04f)) return;
	FxClock = 0.f;
	ARSGFx* Fx = ARSGFx::Get(GetWorld());
	if (!Fx) return;
	if (bDead)
	{
		FVector P = GetActorLocation();
		P.Z = FMath::Max(P.Z, 30.0);
		Fx->Smoke(P, 0.8f, SinkTime < 5.f ? 1.f : 0.75f);
		return;
	}
	if (Health < MaxHealth * 0.5f && FMath::FRand() < 0.3f)
	{
		Fx->Smoke(HullPoint(FVector(-260.f, 0.f, 100.f)), 0.5f, 0.7f);
	}
	const float Sp = FMath::Clamp(Speed / 2000.f, 0.f, 1.2f);
	if (Sp < 0.2f) return;
	const FVector Fwd = GetActorForwardVector(), Right = GetActorRightVector();
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		Fx->Spray(HullPoint(FVector(120.f, Side * 130.f, 10.f)), Fwd * Speed * 0.55f + Right * (Side * 380.f * Sp) + FVector(0, 0, 260.f * Sp), 0.8f);
	}
	Fx->Spray(HullPoint(FVector(-340.f, 0.f, 10.f)), Fwd * Speed * 0.2f + FVector(0, 0, 320.f * Sp), 0.9f);
}

void ARSGPirateSkiff::OnVesselDestroyed()
{
	if (ARSGFx* Fx = ARSGFx::Get(GetWorld()))
	{
		Fx->Explosion(GetActorLocation() + FVector(0, 0, 100), 1.f);
		Fx->Splash(GetActorLocation(), 2.5f);
	}
}

void ARSGPirateSkiff::FireAtShipFx()
{
	ARSGFx* Fx = ARSGFx::Get(GetWorld());
	if (!Fx || !TargetShip.IsValid()) return;
	const FVector Local = TargetShip->GetActorTransform().InverseTransformPosition(GetActorLocation());
	const float Side = Local.Y >= 0.f ? 1.f : -1.f;
	const bool bHit = FMath::FRand() < 0.65f;
	const FVector Target = TargetShip->HullPoint(FVector(FMath::Clamp((float)Local.X, -2200.f, 2200.f) + FMath::FRandRange(-700.f, 700.f),
		Side * (bHit ? 530.f : FMath::FRandRange(700.f, 1400.f)), bHit ? FMath::FRandRange(80.f, 380.f) : 0.f));
	const FVector Muzzle = HullPoint(FVector(270.f, 0.f, 80.f));
	Fx->Tracer(Muzzle, Target, bHit, 1.f);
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
	if (ARSGFx* Fx = ARSGFx::Get(GetWorld())) Fx->Rocket(HullPoint(FVector(0.f, 0.f, 150.f)), TargetShip->HullPoint(FVector(FMath::FRandRange(-1200.f, 1200.f), 0.f, 450.f)));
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
			FireAtShipFx();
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

			if (FVector::Dist(AimPoint, TargetShip->GetActorLocation()) < 1600.f || FVector::Dist(GetActorLocation(), TargetShip->GetActorLocation()) < 7000.f)
			{
				TargetShip->ApplyDamage(Stats.BulletDamage);
				FireAtShipFx();
			}
			else if (ARSGFx* Fx = ARSGFx::Get(GetWorld()))
			{
				Fx->Tracer(HullPoint(FVector(270.f, 0.f, 80.f)), FVector(AimPoint.X, AimPoint.Y, 0.0), false, 1.f);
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
