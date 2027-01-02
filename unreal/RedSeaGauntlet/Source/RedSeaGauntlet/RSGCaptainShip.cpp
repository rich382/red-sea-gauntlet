#include "RSGCaptainShip.h"
#include "RSGPirateSkiff.h"
#include "RSGGameInstance.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "RSGFx.h"
#include "Engine/World.h"
#include "EngineUtils.h"

ARSGCaptainShip::ARSGCaptainShip()
{
	Collision->SetBoxExtent(FVector(3000.f, 500.f, 600.f));
	HullHalfLength = 3300.f;
	HullHalfWidth = 530.f;
	WaveResponse = 0.35f;
	WaveDamping = 1.2f;
	CameraBoom->TargetArmLength = 6200.f;
	CameraBoom->SetRelativeLocation(FVector(600.f, 0.f, 1500.f));
	TurretMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TurretMesh"));
	TurretMesh->SetupAttachment(Collision);
	TurretMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TurretMesh->SetRelativeLocation(FVector(150.f, 230.f, 655.f));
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
	if (UStaticMesh* Turret = LoadHeroMesh(TEXT("/Game/Gfx/Mesh/SM_Gun3_F.SM_Gun3_F")))
	{
		TurretMesh->SetStaticMesh(Turret);
		TurretMesh->SetRelativeScale3D(FVector(0.87f));
		GunnerIdx = AddCrew(TEXT("SM_GuardGunner"), FVector(150.f, 230.f, 603.f), 0.f, false, 180.f, 0.f);
		FirstGuard = AddCrew(TEXT("SM_GuardRifle"), FVector(-900.f, 300.f, 603.f), 90.f, true, 100.f, 0.6f, 1.75f);
		AddCrew(TEXT("SM_GuardRifle"), FVector(800.f, -310.f, 813.f), -90.f, true, 100.f, 0.6f, 1.75f);
		AddCrew(TEXT("SM_GuardRifle"), FVector(-250.f, -310.f, 603.f), -90.f, true, 100.f, 0.6f, 1.75f);
		AddCrew(TEXT("SM_GuardReady"), FVector(1300.f, 310.f, 603.f), 60.f, true, 90.f, 0.6f, 1.75f);
	}
	if (UStaticMesh* Cannon = LoadHeroMesh(TEXT("/Game/Gfx/Mesh/SM_Cannon2_F.SM_Cannon2_F")))
	{
		WaterCannonMesh->SetStaticMesh(Cannon);
	}
}

// Refit this pawn as the small work boat used after the freighter is lost.
void ARSGCaptainShip::MakeLaunch()
{
	if (bLaunch) return;
	bLaunch = true;
	const float K = 1.4f;
	Collision->SetBoxExtent(FVector(340.f, 150.f, 90.f) * K);
	HullHalfLength = 330.f * K;
	HullHalfWidth = 145.f * K;
	WaveResponse = 0.8f;
	WaveDamping = 4.5f;
	bOpenHull = true;
	Accel = 1100.f;
	CameraBoom->TargetArmLength = 2100.f;
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 360.f));
	BaseArmLength = 0.f;
	if (UStaticMesh* Boat = LoadHeroMesh(TEXT("/Game/Gfx/Mesh/SM_Skiff2_F.SM_Skiff2_F")))
	{
		HullMesh->SetStaticMesh(Boat);
		HullMesh->SetRelativeScale3D(FVector(K));
	}
	for (UStaticMeshComponent* C : CrewComps) if (C) C->DestroyComponent();
	CrewComps.Reset();
	Crew.Reset();
	WaterCannonMesh->SetVisibility(false);
	const float Deck = 20.f * K, GunX = 190.f, G = 0.8f;
	TurretMesh->SetRelativeScale3D(FVector(0.87f * G));
	TurretMesh->SetRelativeLocation(FVector(GunX, 0.f, Deck + 52.f * G));
	GunnerIdx = AddCrew(TEXT("SM_GuardGunner"), FVector(GunX, 0.f, Deck), 0.f, false, 180.f, 0.f);
	if (Crew.IsValidIndex(GunnerIdx)) Crew[GunnerIdx].Comp->SetRelativeScale3D(FVector(G));
	FirstGuard = AddCrew(TEXT("SM_GuardRifle"), FVector(-150.f, 40.f, Deck), 60.f, true, 150.f, 0.6f, 1.75f);
	if (Crew.IsValidIndex(FirstGuard)) Crew[FirstGuard].Comp->SetRelativeScale3D(FVector(G));
}

void ARSGCaptainShip::TickVesselFx(float DeltaSeconds)
{
	if (bLaunch)
	{
		FxClock += DeltaSeconds;
		if (FxClock < 0.04f) return;
		FxClock = 0.f;
		ARSGFx* BoatFx = ARSGFx::Get(GetWorld());
		if (!BoatFx) return;
		if ((bDead || Health < MaxHealth * 0.5f) && FMath::FRand() < 0.3f) BoatFx->Smoke(HullPoint(FVector(-360.f, 0.f, 140.f)), 0.6f, bDead ? 1.f : 0.7f);
		const float Sp = FMath::Clamp(Speed / 2000.f, 0.f, 1.2f);
		if (bDead || Sp < 0.2f) return;
		const FVector Fwd = GetActorForwardVector(), Right = GetActorRightVector();
		for (int32 Side = -1; Side <= 1; Side += 2)
			BoatFx->Spray(HullPoint(FVector(200.f, Side * 210.f, 0.f)), Fwd * Speed * 0.55f + Right * (Side * 520.f * Sp) + FVector(0, 0, 150.f * Sp), 0.65f);
		BoatFx->Spray(HullPoint(FVector(-500.f, 0.f, 0.f)), Fwd * Speed * 0.2f + FVector(0, 0, 160.f * Sp), 0.7f);
		return;
	}
	FxClock += DeltaSeconds;
	const float Hurt = 1.f - Health / FMath::Max(1.f, MaxHealth);
	const float Interval = 0.15f;
	if (FxClock < Interval) return;
	FxClock = 0.f;
	ARSGFx* Fx = ARSGFx::Get(GetWorld());
	if (!Fx) return;
	if (FMath::FRand() < 0.6f) Fx->Smoke(HullPoint(FVector(-2640.f, 0.f, 1880.f)), 0.9f, 0.4f);
	if (Hurt > 0.4f || bDead)
	{
		Fx->Smoke(HullPoint(FVector(-900.f, 150.f, 650.f)), 1.6f, Hurt > 0.7f || bDead ? 1.f : 0.7f);
	}
	if (bDead)
	{
		Fx->Smoke(HullPoint(FVector(1100.f, 200.f, 650.f)), 1.8f, 1.f);
	}
	else if (Speed > 400.f)
	{
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			for (int32 I = 0; I < 2; ++I)
			{
				const float X = FMath::FRandRange(2300.f, 3100.f);
				const float Y = 530.f * FMath::Clamp(1.f - (X - 1000.f) / 2350.f, 0.f, 1.f) + 40.f;
				const FVector Out = GetActorRightVector() * (Side * FMath::FRandRange(250.f, 500.f)) + GetActorForwardVector() * Speed * 0.85f + FVector(0, 0, FMath::FRandRange(100.f, 220.f));
				Fx->Spray(HullPoint(FVector(X, Side * Y, 0.f)), Out, 1.3f);
			}
		}
	}
}

void ARSGCaptainShip::OnVesselDestroyed()
{
	if (bLaunch)
	{
		TurretMesh->SetVisibility(false);
		if (ARSGFx* BoatFx = ARSGFx::Get(GetWorld())) BoatFx->Explosion(GetActorLocation() + FVector(0, 0, 150), 1.2f, true);
		return;
	}
	if (ARSGFx* Fx = ARSGFx::Get(GetWorld()))
	{
		Fx->Explosion(HullPoint(FVector(-900.f, 150.f, 750.f)), 2.2f);
		Fx->Explosion(HullPoint(FVector(1100.f, 200.f, 750.f)), 1.6f);
	}
}

void ARSGCaptainShip::AimGuards(const FVector& Target)
{
	AimAllCrew(Target);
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
	Fx->Tracer(Muzzle, End, bForceHit, bLaunch ? 0.9f : 1.3f);
}

void ARSGCaptainShip::ConfigureFromCareer(const FRGCareer& Career)
{
	if (Career.Role == ERSGRole::Captain && Career.bInLaunch) MakeLaunch();
	Stats = RSG::ComputeCaptain(Career);
	MaxHealth = Health = Career.HullHp > 1.f ? Career.HullHp : Stats.MaxHp;
	MaxHealth = Stats.MaxHp;
	MaxSpeed = Stats.MaxSpeed;
	TurnRate = Stats.TurnRate;
	FlaresLeft = Stats.FlareCharges;
	DamageReduction = Stats.DamageReduction;
	SecurityLevel = RSG::UpgradeLevel(Career, TEXT("securityTeam"));
	LradLevel = RSG::UpgradeLevel(Career, TEXT("lrad"));
	if (bLaunch) { SecurityLevel = 0; LradLevel = 0; }
}

void ARSGCaptainShip::ConfigureDefense(int32 Threat)
{
	DefenseLevel = FMath::Max(1, Threat);
	Stats.WaterForce = 1500.f;
	Stats.WaterRange = 4500.f;
	Stats.WaterCooldown = 8.f;
	Stats.FlareRadius = 6000.f;
	FlaresLeft = Threat;
	AutoFireClock = 4.f;
	DefenseClock = 14.f;
}

// Hand the captured ship to the pirates. Their skiff upgrades apply on the run home.
void ARSGCaptainShip::MakePrize(const FRGCareer& Career)
{
	const FRGPirateStats P = RSG::ComputePirate(Career);
	const int32 Out = FMath::Max(1, RSG::UpgradeLevel(Career, TEXT("outboards")));
	const int32 Hull = RSG::UpgradeLevel(Career, TEXT("skiffHull"));
	const float Cond = FMath::Clamp(Health / FMath::Max(1.f, MaxHealth), 0.f, 1.f);
	bPrize = true;
	bPlayerControlledVessel = true;
	bCanBeBoarded = true;
	bBoarded = false;
	bFiring = false;
	DefenseLevel = 0;
	Suppression = 0.f;
	BoardingThreat = 0.f;
	SkiffsDefeated = 0;
	Stats = FRGCaptainStats();
	MaxHealth = 300.f + 30.f * Hull;
	Health = MaxHealth * FMath::Max(0.6f, Cond);
	Stats.MaxHp = MaxHealth;
	Stats.TurretFireRate = P.FireRate;
	Stats.TurretDamage = P.BulletDamage * 1.2f;
	Stats.WireLevel = RSG::UpgradeLevel(Career, TEXT("grapples"));
	Stats.WaterForce = 900.f;
	Stats.WaterRange = 6000.f;
	Stats.WaterCooldown = 6.f;
	Stats.FlareCooldown = 6.f;
	Stats.FlareRadius = 6000.f;
	FlaresLeft = 3;
	WaterCooldown = FlareCooldown = 0.f;
	DamageReduction = 0.08f * Hull;
	PrizeRpgDamage = P.RpgDamage * 2.f;
	PrizeRpgCooldown = P.RpgCooldown;
	SecurityLevel = 1;
	LradLevel = 0;
	AutoFireClock = 2.f;
	MaxSpeed = 1500.f + 120.f * (Out - 1);
	TurnRate = 30.f + 3.f * (Out - 1);
	Accel = 600.f;
	Throttle = 1.f;
	Steer = 0.f;
	ThrottleInput = 0.f;
	BaseArmLength = 0.f;
	if (GunnerIdx != INDEX_NONE)
	{
		for (UStaticMeshComponent* C : CrewComps) if (C) C->DestroyComponent();
		CrewComps.Reset();
		Crew.Reset();
		GunnerIdx = AddCrew(TEXT("SM_CrewGunner"), FVector(150.f, 230.f, 603.f), 0.f, false, 180.f, 0.f);
		if (Crew.IsValidIndex(GunnerIdx)) Crew[GunnerIdx].Comp->SetRelativeScale3D(FVector(1.16f));
		FirstGuard = AddCrew(TEXT("SM_CrewRifle"), FVector(-900.f, 300.f, 603.f), 90.f, true, 100.f, 0.6f, 1.4f);
		AddCrew(TEXT("SM_CrewRifle"), FVector(800.f, -310.f, 813.f), -90.f, true, 100.f, 0.6f, 1.4f);
		AddCrew(TEXT("SM_CrewRifle"), FVector(-250.f, -310.f, 603.f), -90.f, true, 100.f, 0.6f, 1.4f);
		AddCrew(TEXT("SM_CrewRifle"), FVector(1300.f, 310.f, 603.f), 60.f, true, 90.f, 0.6f, 1.4f);
		for (int32 I = FirstGuard; I >= 0 && I < Crew.Num(); ++I) Crew[I].Comp->SetRelativeScale3D(FVector(1.25f));
	}
}

ARSGPirateSkiff* ARSGCaptainShip::NearestSkiff(const FVector& Around, float Range, bool bIncludePlayer) const
{
	ARSGPirateSkiff* Best = nullptr;
	float BestD = Range;
	for (TActorIterator<ARSGPirateSkiff> It(GetWorld()); It; ++It)
	{
		if (It->bDead || It->bEscort || (It->bPlayerControlledVessel && !bIncludePlayer)) continue;
		const float D = FVector::Dist2D(It->GetActorLocation(), Around);
		if (D < BestD) { BestD = D; Best = *It; }
	}
	return Best;
}

void ARSGCaptainShip::StartFire() { bFiring = true; }
void ARSGCaptainShip::StopFire() { bFiring = false; }

void ARSGCaptainShip::FireWaterCannon()
{
	if (bPrize && PrizeRpgDamage > 0.f)
	{
		if (WaterCooldown > 0.f || bDead) return;
		ARSGPirateSkiff* K = NearestSkiff(AimPoint, 2500.f, false);
		if (!K) K = NearestSkiff(GetActorLocation(), 12000.f, false);
		if (!K || FVector::Dist2D(K->GetActorLocation(), GetActorLocation()) > 16000.f) return;
		WaterCooldown = PrizeRpgCooldown;
		const FVector L = GetActorTransform().InverseTransformPosition(K->GetActorLocation());
		const FVector From = HullPoint(FVector(FMath::Clamp((float)L.X, -1200.f, 1200.f), L.Y > 0 ? 560.f : -560.f, 800.f));
		if (ARSGFx* Fx = ARSGFx::Get(GetWorld()))
			Fx->Rocket(From, K->GetActorLocation() + FVector(0, 0, 60) + K->GetActorForwardVector() * K->Speed * (FVector::Dist(From, K->GetActorLocation()) / 8000.f));
		K->ApplyDamage(PrizeRpgDamage);
		if (K->bDead) ++SkiffsDefeated;
		else if (K->bBoarder) { K->ApplyKnockback((K->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() * 900.f); K->Disrupt(1.5f); }
		return;
	}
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
		if (!Skiff || Skiff->bDead || Skiff->bEscort || (Skiff->bPlayerControlledVessel && DefenseLevel == 0))
		{
			continue;
		}
		const FVector To = Skiff->GetActorLocation() - Origin;
		if (To.Size() <= Stats.WaterRange)
		{
			if (Fx && JetsFired < 3)
			{
				if (JetsFired == 0) WaterCannonMesh->SetWorldRotation(FRotator(0.f, (Skiff->GetActorLocation() - Nozzle).Rotation().Yaw, 0.f));
				Fx->WaterJet(Nozzle, Skiff->GetActorLocation(), this, Skiff);
				++JetsFired;
			}
			Skiff->ApplyKnockback(To.GetSafeNormal() * Stats.WaterForce);
			Skiff->ApplyDamage(DefenseLevel > 0 ? 3.f : 8.f);
			if (Skiff->bDead) ++SkiffsDefeated;
		}
	}
	if (Fx && JetsFired == 0)
	{
		WaterCannonMesh->SetWorldRotation(FRotator(0.f, GetActorRotation().Yaw - 60.f, 0.f));
		Fx->WaterJet(Nozzle, HullPoint(FVector(3500.f, -3500.f, 0.f)), this, nullptr);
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
			if (!Skiff->bEscort && FVector::Dist(Skiff->GetActorLocation(), GetActorLocation()) < Stats.FlareRadius)
			{
				Skiff->Disrupt(2.4f);
			}
		}
	}
	if (ARSGFx* Fx = ARSGFx::Get(GetWorld())) Fx->Flares(HullPoint(bLaunch ? FVector(-200.f, 0.f, 250.f) : FVector(-1900.f, 0.f, 1300.f)), GetActorForwardVector(), GetActorForwardVector() * Speed);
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
	if (Crew.IsValidIndex(GunnerIdx))
	{
		const float GunYaw = TurretMesh->GetRelativeRotation().Yaw;
		Crew[GunnerIdx].Yaw = Crew[GunnerIdx].WantYaw = GunYaw;
		Crew[GunnerIdx].Comp->SetRelativeRotation(FRotator(0.f, GunYaw, 0.f));
	}
	GuardClock -= DeltaSeconds;
	if (GuardClock <= 0.f && !bScripted)
	{
		GuardClock = 0.5f;
		if (ARSGPirateSkiff* Threat = NearestSkiff(GetActorLocation(), 12000.f, DefenseLevel > 0)) AimGuards(Threat->GetActorLocation());
		else for (FRSGCrew& K : Crew) if (K.bAims) K.WantYaw = K.RestYaw;
	}
	FireCooldown = FMath::Max(0.f, FireCooldown - DeltaSeconds);
	WaterCooldown = FMath::Max(0.f, WaterCooldown - DeltaSeconds);
	FlareCooldown = FMath::Max(0.f, FlareCooldown - DeltaSeconds);

	const FVector ToAim = (AimPoint - TurretMesh->GetComponentLocation()).GetSafeNormal();
	if (!ToAim.IsNearlyZero())
	{
		TurretMesh->SetWorldRotation(FRotator(0.f, ToAim.Rotation().Yaw, 0.f));
	}

	if (bFiring && FireCooldown <= 0.f && bPlayerControlledVessel && !bDead)
	{
		// forgiving aim: snap to a skiff close to the cursor
		if (ARSGPirateSkiff* Near = NearestSkiff(AimPoint, 700.f, false))
		{
			if (FVector::Dist2D(Near->GetActorLocation(), TurretMesh->GetComponentLocation()) < 18000.f)
			{
				FireCooldown = 1.f / FMath::Max(1.f, Stats.TurretFireRate);
				FireShotFx(Near->GetActorLocation() + FVector(0, 0, 60), true);
				Near->ApplyDamage(Stats.TurretDamage);
				if (Near->bDead) ++SkiffsDefeated;
			}
		}
	}
	if (bFiring && FireCooldown <= 0.f && bPlayerControlledVessel && !bDead)
	{
		FireCooldown = 1.f / FMath::Max(1.f, Stats.TurretFireRate);
		const FVector Start = TurretMesh->GetComponentLocation();
		const FVector End = Start + (AimPoint - Start).GetSafeNormal() * 18000.f;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(RSGTurret), true, this);
		GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Pawn, Params);
		FireShotFx(Hit.bBlockingHit ? FVector(Hit.ImpactPoint) : AimPoint, Hit.bBlockingHit);
		ARSGPirateSkiff* Skiff = Cast<ARSGPirateSkiff>(Hit.GetActor());
		if (Skiff && !Skiff->bEscort)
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

	if (bDead || bEscorted) return;
	AutoFireClock -= DeltaSeconds;
	if (bPlayerControlledVessel && SecurityLevel > 0 && AutoFireClock <= 0.f)
	{
		if (ARSGPirateSkiff* K = NearestSkiff(GetActorLocation(), 9000.f, false))
		{
			AutoFireClock = 0.6f / SecurityLevel;
			const bool bHit = FMath::FRand() < 0.6f;
			const FVector L = GetActorTransform().InverseTransformPosition(K->GetActorLocation());
			FVector From = HullPoint(FVector(FMath::Clamp((float)L.X, -1200.f, 1200.f), L.Y > 0 ? 450.f : -450.f, 900.f));
			if (FirstGuard != INDEX_NONE)
			{
				const int32 G = FirstGuard + (L.Y > 0 ? 0 : (L.X > 300.f ? 1 : 2));
				From = CrewMuzzle(G);
			}
			if (ARSGFx* Fx = ARSGFx::Get(GetWorld())) Fx->Tracer(From, K->GetActorLocation() + (bHit ? FVector(0, 0, 60) : FVector(FMath::FRandRange(-600.f, 600.f), FMath::FRandRange(-600.f, 600.f), 0)), bHit, 0.8f);
			if (bHit) { K->ApplyDamage(10.f); if (K->bDead) ++SkiffsDefeated; }
		}
	}
	if (DefenseLevel > 0)
	{
		Suppression = FMath::Max(0.f, Suppression - 0.12f * DeltaSeconds);
		AutoFireClock += DeltaSeconds * 0.75f * Suppression;
		// AI merchant crew defends against the player's raid
		ARSGPirateSkiff* K = NearestSkiff(GetActorLocation(), 10000.f, true);
		if (K)
		{
			AimPoint = K->GetActorLocation();
			if (AutoFireClock <= 0.f)
			{
				AutoFireClock = 1.3f - 0.15f * DefenseLevel;
				const bool bHit = FMath::FRand() < 0.35f + 0.07f * DefenseLevel;
				FireShotFx(K->GetActorLocation() + (bHit ? FVector(0, 0, 60) : FVector(FMath::FRandRange(-700.f, 700.f), FMath::FRandRange(-700.f, 700.f), -40.f)), bHit);
				if (bHit) K->ApplyDamage(2.5f + 1.5f * DefenseLevel);
			}
			DefenseClock -= DeltaSeconds * (1.f - Suppression);
			if (DefenseClock <= 0.f && DefenseLevel >= 2 && FVector::Dist2D(K->GetActorLocation(), GetActorLocation()) < 4500.f)
			{
				DefenseClock = 16.f - 2.f * DefenseLevel;
				if (FlaresLeft > 0 && FMath::RandBool()) FireFlares(); else FireWaterCannon();
			}
		}
		return;
	}

	if (bLaunch) return; // too small to board

	TArray<AActor*> Skiffs;
	UGameplayStatics::GetAllActorsOfClass(this, ARSGPirateSkiff::StaticClass(), Skiffs);
	float Threat = 0.f;
	for (AActor* Actor : Skiffs)
	{
		ARSGPirateSkiff* Skiff = Cast<ARSGPirateSkiff>(Actor);
		if (!Skiff || Skiff->bDead || Skiff->bPlayerControlledVessel || Skiff->bEscort)
		{
			continue;
		}
		const float Dist = FVector::Dist(Skiff->GetActorLocation(), GetActorLocation());
		Skiff->SlowFactor = (LradLevel > 0 && Dist < 5000.f + 1000.f * LradLevel) ? 1.f - 0.15f * LradLevel : 1.f;
		if (Skiff->bBoarder)
		{
			if (Skiff->bLatched) Threat += (bPrize ? 12.f : 26.f) * (1.f - 0.12f * Stats.WireLevel) * DeltaSeconds;
			continue;
		}
		if (bPrize) continue;
		if (Dist < 2800.f)
		{
			Threat += 18.f * DeltaSeconds * (Stats.WireLevel > 0 ? 0.7f : 1.f);
			ApplyDamage(6.f * DeltaSeconds);
		}
	}
	BoardingThreat = FMath::Clamp(BoardingThreat + Threat - 8.f * DeltaSeconds, 0.f, 100.f);
	if (bBoarded)
	{
		BoardingThreat = 100.f;
	}
	else if (BoardingThreat >= 100.f && bCanBeBoarded && bPlayerControlledVessel && !bDead)
	{
		bBoarded = true;
	}
	else if (BoardingThreat >= 100.f)
	{
		ApplyDamage(40.f);
		BoardingThreat = 35.f;
	}
}
