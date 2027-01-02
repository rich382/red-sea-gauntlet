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
	BowGun->SetRelativeLocation(FVector(155.f, 0.f, 56.f));
	BowGun->SetRelativeScale3D(FVector(0.75f));
	MaxSpeed = 2400.f;
	TurnRate = 78.f;
	Accel = 900.f;
	MaxHealth = Health = 110.f;
}

void ARSGPirateSkiff::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Gun = LoadHeroMesh(TEXT("/Game/Gfx/Mesh/SM_Gun3_F.SM_Gun3_F")))
	{
		BowGun->SetStaticMesh(Gun);
	}
	if (UStaticMesh* Skiff = LoadHeroMesh(TEXT("/Game/Gfx/Mesh/SM_Skiff2_F.SM_Skiff2_F")))
	{
		HullMesh->SetStaticMesh(Skiff);
		GunnerIdx = AddCrew(TEXT("SM_CrewGunner"), FVector(155.f, 0.f, 20.f), 0.f, false, 75.f, 0.f);
		AddCrew(TEXT("SM_CrewHelm"), FVector::ZeroVector, 0.f, false, 0.f, 0.f);
		RifleIdx = AddCrew(TEXT("SM_CrewRifle"), FVector(-45.f, 5.f, 20.f), 0.f, true, 120.f, 1.f, 1.12f);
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
		Fx->Spray(HullPoint(FVector(140.f, Side * 150.f, 0.f)), Fwd * Speed * 0.55f + Right * (Side * 480.f * Sp) + FVector(0, 0, 130.f * Sp), 0.5f);
	}
	Fx->Spray(HullPoint(FVector(-360.f, 0.f, 0.f)), Fwd * Speed * 0.2f + FVector(0, 0, 140.f * Sp), 0.55f);
}

void ARSGPirateSkiff::OnVesselDestroyed()
{
	if (GunnerIdx != INDEX_NONE) BowGun->SetVisibility(false);
	if (ARSGFx* Fx = ARSGFx::Get(GetWorld()))
	{
		Fx->Explosion(GetActorLocation() + FVector(0, 0, 120), 1.f, true);
	}
}

void ARSGPirateSkiff::AimGun(const FVector& Target)
{
	const FVector L = GetActorTransform().InverseTransformPosition(Target) - BowGun->GetRelativeLocation();
	const float Yaw = FMath::Clamp((float)L.Rotation().Yaw, -75.f, 75.f);
	BowGun->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
	if (Crew.IsValidIndex(GunnerIdx)) { Crew[GunnerIdx].Yaw = Crew[GunnerIdx].WantYaw = Yaw; Crew[GunnerIdx].Comp->SetRelativeRotation(FRotator(0.f, Yaw, 0.f)); }
	AimCrew(RifleIdx, Target);
}

void ARSGPirateSkiff::FireAtShipFx()
{
	ARSGFx* Fx = ARSGFx::Get(GetWorld());
	if (!Fx || !TargetShip.IsValid()) return;
	const FVector Local = TargetShip->GetActorTransform().InverseTransformPosition(GetActorLocation());
	const float Side = Local.Y >= 0.f ? 1.f : -1.f;
	const bool bHit = FMath::FRand() < 0.8f;
	const FVector Target = TargetShip->bLaunch
		? TargetShip->HullPoint(FVector(FMath::FRandRange(-300.f, 300.f), Side * (bHit ? 180.f : FMath::FRandRange(400.f, 800.f)), bHit ? 80.f : 0.f))
		: TargetShip->HullPoint(FVector(FMath::Clamp((float)Local.X, -2200.f, 2200.f) + FMath::FRandRange(-700.f, 700.f),
		Side * (bHit ? 530.f : FMath::FRandRange(800.f, 1500.f)), bHit ? FMath::FRandRange(80.f, 380.f) : 0.f));
	AimGun(Target);
	const FVector Muzzle = BowGun->GetComponentTransform().TransformPosition(FVector(165.f, 0.f, 79.f));
	Fx->Tracer(Muzzle, Target, bHit, 0.8f);
	if (Crew.IsValidIndex(RifleIdx) && FMath::FRand() < 0.35f)
	{
		Fx->Tracer(CrewMuzzle(RifleIdx), Target + FVector(FMath::FRandRange(-300.f, 300.f), 0.f, 0.f), bHit, 0.55f);
	}
}

void ARSGPirateSkiff::ConfigureFromCareer(const FRGCareer& Career)
{
	Stats = RSG::ComputePirate(Career);
	MaxHealth = Stats.MaxHp;
	Health = Career.HullHp > 1.f ? Career.HullHp : Stats.MaxHp;
	MaxSpeed = Stats.MaxSpeed;
	TurnRate = Stats.TurnRate;
	DamageReduction = RSG::UpgradeLevel(Career, TEXT("skiffHull")) * 0.1f;
	CaptureTime = 12.f * (1.f - 0.15f * RSG::UpgradeLevel(Career, TEXT("grapples")));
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

void ARSGPirateSkiff::MakeEscort(ARSGCaptainShip* Ship, float Offset, float Damage)
{
	bFiring = false;
	bScripted = false;
	bIsAI = true;
	bPlayerControlledVessel = false;
	bEscort = true;
	bWingman = true;
	WingOffset = Offset;
	TargetShip = Ship;
	Health = MaxHealth;
	DamageReduction = 0.f;
	DisruptTime = 0.f;
	AIDamage = Damage;
	AIFireInterval = 0.5f;
	FireCooldown = 0.5f;
	MaxSpeed = FMath::Max(MaxSpeed, 2800.f);
	Accel = 1400.f;
	SetActorEnableCollision(false);
}

void ARSGPirateSkiff::MakePatrol()
{
	bPatrol = true;
	if (GunnerIdx == INDEX_NONE) return;
	for (UStaticMeshComponent* C : CrewComps) if (C) C->DestroyComponent();
	CrewComps.Reset();
	Crew.Reset();
	BowGun->SetRelativeLocation(FVector(155.f, 0.f, 56.f));
	GunnerIdx = AddCrew(TEXT("SM_GuardGunner"), FVector(155.f, 0.f, 14.f), 0.f, false, 75.f, 0.f);
	if (Crew.IsValidIndex(GunnerIdx)) Crew[GunnerIdx].Comp->SetRelativeScale3D(FVector(0.8f));
	RifleIdx = AddCrew(TEXT("SM_GuardRifle"), FVector(-60.f, 30.f, 14.f), 0.f, true, 150.f, 0.8f, 1.4f);
	const int32 Second = AddCrew(TEXT("SM_GuardReady"), FVector(-170.f, -35.f, 14.f), 0.f, true, 120.f, 0.8f, 1.4f);
	for (int32 I = RifleIdx; I >= 0 && I <= Second && I < Crew.Num(); ++I) Crew[I].Comp->SetRelativeScale3D(FVector(0.8f));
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
	TargetShip->Suppress(1.f);
	TargetShip->ApplyDamage(Stats.RpgDamage * 0.35f);
	if (ARSGFx* Fx = ARSGFx::Get(GetWorld()))
	{
		const FVector L = TargetShip->GetActorTransform().InverseTransformPosition(GetActorLocation());
		const float Flight = FVector::Dist(GetActorLocation(), TargetShip->GetActorLocation()) / 8000.f;
		const FVector Hit = TargetShip->HullPoint(FVector(FMath::Clamp((float)L.X, -1200.f, 1200.f) + FMath::FRandRange(-400.f, 400.f), L.Y >= 0 ? 560.f : -560.f, FMath::FRandRange(200.f, 500.f)));
		AimCrew(RifleIdx, Hit);
		Fx->Rocket(Crew.IsValidIndex(RifleIdx) ? CrewMuzzle(RifleIdx) : HullPoint(FVector(0.f, 0.f, 180.f)), Hit + TargetShip->GetActorForwardVector() * TargetShip->Speed * Flight);
	}
}

void ARSGPirateSkiff::ApplyKnockback(const FVector& Impulse)
{
	const float Resist = 1.f - Stats.KnockbackResist;
	AddActorWorldOffset(Impulse * Resist * 0.35f, true);
	Speed *= 0.45f;
	if (bLatched) { bLatched = false; RelatchDelay = 4.f; }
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

	if (bMoored)
	{
		Throttle = 0.f; Steer = 0.f; Speed = 0.f;
		ApplyWaveMotion(DeltaSeconds);
		return;
	}
	RelatchDelay = FMath::Max(0.f, RelatchDelay - DeltaSeconds);
	if (bBoarder && bIsAI && TargetShip.IsValid() && !bDead)
	{
		const FRotator ShipYaw(0.f, TargetShip->GetActorRotation().Yaw, 0.f);
		const FVector Slot = TargetShip->GetActorLocation() + ShipYaw.RotateVector(FVector(LatchX, LatchSide * 780.f, 0.f));
		FVector To = Slot - GetActorLocation(); To.Z = 0.f;
		const float Gap = To.Size();
		if (!bLatched && Gap < 650.f && RelatchDelay <= 0.f && DisruptTime <= 0.f) bLatched = true;
		if (bLatched && DisruptTime > 0.f) { bLatched = false; RelatchDelay = 2.f; }
		if (bLatched)
		{
			const FVector Cur = GetActorLocation();
			FVector Next = FMath::VInterpTo(Cur, Slot, DeltaSeconds, 4.f);
			Next.Z = Cur.Z;
			SetActorLocationAndRotation(Next, FRotator(GetActorRotation().Pitch, ShipYaw.Yaw, GetActorRotation().Roll));
			Speed = TargetShip->Speed;
			Steer = 0.f;
			ApplyWaveMotion(DeltaSeconds);
			TickVesselFx(DeltaSeconds);
			AimGun(TargetShip->GetActorLocation());
			FireCooldown -= DeltaSeconds;
			if (FireCooldown <= 0.f) { FireCooldown = 0.6f; FireAtShipFx(); }
			return;
		}
		// lead the target so the skiff closes from astern; drop back if it overshoots
		const FVector ShipFwd = ShipYaw.Vector();
		const float Ahead = FVector::DotProduct(To, ShipFwd);
		const bool bOvershot = Ahead < -200.f && TargetShip->Speed > 400.f;
		const FVector Lead = To + ShipFwd * (bOvershot ? 1500.f : (Ahead < 0.f ? 0.f : FMath::Min(Gap, 1500.f)));
		Steer = FMath::Clamp((float)FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Lead.Rotation().Yaw) / 30.f, -1.f, 1.f);
		const float Match = FMath::Clamp(TargetShip->Speed / FMath::Max(1.f, MaxSpeed), 0.f, 1.f);
		float Want = bOvershot ? Match * 0.6f : FMath::Clamp(Match + Gap / 1500.f, 0.3f, 1.f);
		if (RelatchDelay > 0.f) Want = Match * 0.8f;
		else if (!bOvershot) Want = FMath::Min(1.f, FMath::Max(Want * SlowFactor, Match + 0.15f));
		Throttle = Want;
		if (DisruptTime > 0.f) Throttle *= 0.35f;
		DisruptTime = FMath::Max(0.f, DisruptTime - DeltaSeconds);
		Super::Tick(DeltaSeconds);
		return;
	}

	if (bEscort && TargetShip.IsValid() && !bDead)
	{
		const FRotator ShipYaw(0.f, TargetShip->GetActorRotation().Yaw, 0.f);
		const FVector Goal = TargetShip->GetActorLocation() + ShipYaw.RotateVector(FVector(FMath::Abs(WingOffset) - 800.f, (WingOffset > 0 ? 1.f : -1.f) * 1700.f, 0.f));
		FVector To = Goal - GetActorLocation(); To.Z = 0.f;
		const float Gap = To.Size();
		if (Gap > 20000.f) { SetActorLocation(FVector(Goal.X, Goal.Y, GetActorLocation().Z)); }
		const FVector Fwd = ShipYaw.Vector();
		const float Along = FVector::DotProduct(To, Fwd);
		const FVector Lead = To + Fwd * 1500.f;
		Steer = FMath::Clamp((float)FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Lead.Rotation().Yaw) / 30.f, -1.f, 1.f);
		const float Match = TargetShip->Speed / FMath::Max(1.f, MaxSpeed);
		Throttle = FMath::Clamp(Match + Along / 2500.f + (Gap > 4000.f ? 1.f : 0.f), 0.f, 1.f);
		FireCooldown = FMath::Max(0.f, FireCooldown - DeltaSeconds);
		if (ARSGPirateSkiff* Foe = TargetShip->NearestSkiff(GetActorLocation(), 8000.f, false))
		{
			AimGun(Foe->GetActorLocation());
			if (FireCooldown <= 0.f && !TargetShip->bEscorted)
			{
				FireCooldown = AIFireInterval;
				const bool bHit = FMath::FRand() < 0.6f;
				if (ARSGFx* Fx = ARSGFx::Get(GetWorld()))
					Fx->Tracer(BowGun->GetComponentTransform().TransformPosition(FVector(165.f, 0.f, 79.f)), Foe->GetActorLocation() + (bHit ? FVector(0, 0, 60) : FVector(FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-500.f, 500.f), 0)), bHit, 0.8f);
				if (bHit) { Foe->ApplyDamage(AIDamage); if (Foe->bDead) ++TargetShip->SkiffsDefeated; }
			}
		}
		Super::Tick(DeltaSeconds);
		return;
	}

	if (bIsAI && TargetShip.IsValid() && !bDead)
	{
		const FVector ToShip = TargetShip->GetActorLocation() - GetActorLocation();
		const float Dist = ToShip.Size2D();
		const FVector Goal = bWingman ? TargetShip->HullPoint(FVector(WingOffset + 600.f, (WingOffset > 0 ? 1.f : -1.f) * 1500.f, 0.f)) : TargetShip->GetActorLocation();
		const FRotator Desired = (Goal - GetActorLocation()).Rotation();
		const FRotator Current = GetActorRotation();
		const float YawDelta = FMath::FindDeltaAngleDegrees(Current.Yaw, Desired.Yaw);
		Steer = FMath::Clamp(YawDelta / 35.f, -1.f, 1.f);
		Throttle = (Dist > 2200.f ? 1.f : (Dist < 1400.f ? 0.35f : 0.7f)) * SlowFactor;
		if (bWingman && FVector::Dist2D(Goal, GetActorLocation()) < 800.f) Throttle = FMath::Clamp(TargetShip->Speed / MaxSpeed, 0.2f, 1.f);
		if (DisruptTime > 0.f)
		{
			Throttle *= 0.35f;
			Steer *= 0.4f;
		}
		if (Dist < 12000.f) AimGun(TargetShip->GetActorLocation());
		if (Dist < 9000.f && FireCooldown <= 0.f && DisruptTime <= 0.f)
		{
			// halved to keep the original cadence (the cooldown used to tick twice per frame)
			FireCooldown = AIFireInterval * 0.5f;
			if (bWingman) TargetShip->Suppress(0.04f); else TargetShip->ApplyDamage(AIDamage);
			FireAtShipFx();
		}
	}

	DisruptTime = FMath::Max(0.f, DisruptTime - DeltaSeconds);
	RpgCooldown = FMath::Max(0.f, RpgCooldown - DeltaSeconds);
	FireCooldown = FMath::Max(0.f, FireCooldown - DeltaSeconds);

	Super::Tick(DeltaSeconds);

	if (bPlayerControlledVessel && TargetShip.IsValid() && !bDead)
	{
		if (DisruptTime > 0.f) Speed = FMath::Min(Speed, MaxSpeed * 0.6f);
		if (!bScripted) AimGun(AimPoint);
		if (bFiring && FireCooldown <= 0.f)
		{
			FireCooldown = 1.f / FMath::Max(1.f, Stats.FireRate);

			if (FVector::Dist(AimPoint, TargetShip->GetActorLocation()) < 1600.f || FVector::Dist(GetActorLocation(), TargetShip->GetActorLocation()) < 7000.f)
			{
				// suppressing fire: pins the defenders down and only chips the hull
				TargetShip->Suppress(Stats.BulletDamage / 250.f);
				TargetShip->ApplyDamage(Stats.BulletDamage * 0.1f);
				FireAtShipFx();
			}
			else if (ARSGFx* Fx = ARSGFx::Get(GetWorld()))
			{
				Fx->Tracer(BowGun->GetComponentTransform().TransformPosition(FVector(165.f, 0.f, 79.f)), FVector(AimPoint.X, AimPoint.Y, 0.0), false, 0.8f);
			}
		}

		const float Dist = FVector::Dist(GetActorLocation(), TargetShip->GetActorLocation());
		if (Dist < 1800.f)
		{
			CaptureProgress = FMath::Min(100.f, CaptureProgress + 100.f * DeltaSeconds * (1.f + 0.8f * TargetShip->Suppression) / FMath::Max(3.f, CaptureTime));
		}
		else
		{
			CaptureProgress = FMath::Max(0.f, CaptureProgress - 12.f * DeltaSeconds);
		}
	}
}
