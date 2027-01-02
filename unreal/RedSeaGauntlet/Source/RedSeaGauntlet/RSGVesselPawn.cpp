#include "RSGVesselPawn.h"
#include "RSGOceanActor.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "RSGFx.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

ARSGVesselPawn::ARSGVesselPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->SetBoxExtent(FVector(2200.f, 620.f, 700.f));
	Collision->SetCollisionProfileName(TEXT("Pawn"));

	HullMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HullMesh"));
	HullMesh->SetupAttachment(Collision);
	HullMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(Collision);
	CameraBoom->TargetArmLength = 4200.f;
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bUsePawnControlRotation = false;
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 900.f));
	CameraBoom->SetRelativeRotation(FRotator(-14.f, 0.f, 0.f));
	CameraBoom->bInheritPitch = false;
	CameraBoom->bInheritRoll = false;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 6.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom);
	FollowCamera->SetFieldOfView(70.f);

	AutoPossessAI = EAutoPossessAI::Disabled;
}

void ARSGVesselPawn::BeginPlay()
{
	Super::BeginPlay();
	TArray<AActor*> Oceans;
	UGameplayStatics::GetAllActorsOfClass(this, ARSGOceanActor::StaticClass(), Oceans);
	if (Oceans.Num() > 0)
	{
		Ocean = Cast<ARSGOceanActor>(Oceans[0]);
	}
}

UStaticMesh* ARSGVesselPawn::LoadHeroMesh(const TCHAR* Path) const
{
	return LoadObject<UStaticMesh>(nullptr, Path);
}

void ARSGVesselPawn::ApplyHeroMaterials(UStaticMeshComponent* MeshComp) const
{
	if (!MeshComp)
	{
		return;
	}
	const int32 Num = MeshComp->GetNumMaterials();
	for (int32 Index = 0; Index < Num; ++Index)
	{
		FString Slot = MeshComp->GetMaterialSlotNames().IsValidIndex(Index)
			? MeshComp->GetMaterialSlotNames()[Index].ToString()
			: FString();
		if (Slot.IsEmpty() && MeshComp->GetStaticMesh())
		{
			const TArray<FStaticMaterial>& Mats = MeshComp->GetStaticMesh()->GetStaticMaterials();
			if (Mats.IsValidIndex(Index))
			{
				Slot = Mats[Index].MaterialSlotName.ToString();
			}
		}
		Slot.ReplaceInline(TEXT(" "), TEXT(""));
		if (Slot.IsEmpty())
		{
			continue;
		}
		const FString Path = FString::Printf(TEXT("/Game/Materials/M_%s.M_%s"), *Slot, *Slot);
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *Path))
		{
			MeshComp->SetMaterial(Index, Mat);
		}
	}
}

void ARSGVesselPawn::AlignHeroMesh(UStaticMeshComponent* MeshComp) const
{
	if (!MeshComp || !MeshComp->GetStaticMesh())
	{
		return;
	}
	const FBoxSphereBounds Bounds = MeshComp->GetStaticMesh()->GetBounds();
	// Blender hero meshes were authored with length on Y; pawn forward is +X.
	if (Bounds.BoxExtent.Y > Bounds.BoxExtent.X * 1.15f)
	{
		MeshComp->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	}
}

void ARSGVesselPawn::TintFallback(const FLinearColor& Color)
{
	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		HullMesh->SetStaticMesh(Cube);
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (Base)
		{
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
			Mid->SetVectorParameterValue(TEXT("Color"), Color);
			HullMesh->SetMaterial(0, Mid);
		}
	}
}

int32 ARSGVesselPawn::AddCrew(const TCHAR* MeshName, const FVector& At, float Yaw, bool bAims, float Limit, float Sway, float MuzzleScale)
{
	const FString Path = FString::Printf(TEXT("/Game/Gfx/Mesh/%s_F.%s_F"), MeshName, MeshName);
	UStaticMesh* M = LoadHeroMesh(*Path);
	if (!M) { UE_LOG(LogTemp, Error, TEXT("RSG-GFX missing %s"), *Path); return INDEX_NONE; }
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Collision);
	C->SetMobility(EComponentMobility::Movable);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetStaticMesh(M);
	C->SetRelativeLocationAndRotation(At, FRotator(0.f, Yaw, 0.f));
	C->RegisterComponent();
	CrewComps.Add(C);
	FRSGCrew K;
	K.Comp = C; K.Base = At; K.RestYaw = K.Yaw = K.WantYaw = Yaw; K.bAims = bAims; K.Limit = Limit; K.Sway = Sway; K.MuzzleScale = MuzzleScale;
	K.Phase = FMath::FRandRange(0.f, 6.28f);
	return Crew.Add(K);
}

void ARSGVesselPawn::AimCrew(int32 Index, const FVector& Target)
{
	if (!Crew.IsValidIndex(Index)) return;
	FRSGCrew& K = Crew[Index];
	const FVector L = GetActorTransform().InverseTransformPosition(Target) - K.Base;
	const float Delta = FMath::FindDeltaAngleDegrees(K.RestYaw, (float)L.Rotation().Yaw);
	K.WantYaw = K.RestYaw + FMath::Clamp(Delta, -K.Limit, K.Limit);
}

void ARSGVesselPawn::AimAllCrew(const FVector& Target)
{
	for (int32 I = 0; I < Crew.Num(); ++I) if (Crew[I].bAims) AimCrew(I, Target);
}

FVector ARSGVesselPawn::CrewMuzzle(int32 Index) const
{
	if (!Crew.IsValidIndex(Index)) return HullPoint(FVector(0, 0, 150));
	const FRSGCrew& K = Crew[Index];
	return K.Comp->GetComponentTransform().TransformPosition((K.MuzzleScale > 1.5f ? FVector(104.f, 10.f, 179.f) : FVector(82.5f, 11.f, 107.f) * K.MuzzleScale));
}

void ARSGVesselPawn::HideCrew()
{
	for (UStaticMeshComponent* C : CrewComps) if (C) C->SetVisibility(false);
}

FVector ARSGVesselPawn::HullPoint(const FVector& Local) const
{
	return GetActorTransform().TransformPosition(Local);
}

void ARSGVesselPawn::ApplyWaveMotion(float DeltaSeconds)
{
	if (!Ocean.IsValid())
	{
		TArray<AActor*> Oceans;
		UGameplayStatics::GetAllActorsOfClass(this, ARSGOceanActor::StaticClass(), Oceans);
		if (Oceans.Num() > 0) Ocean = Cast<ARSGOceanActor>(Oceans[0]);
		if (!Ocean.IsValid()) return;
	}
	FVector Loc = GetActorLocation();
	const FRotator Current = GetActorRotation();
	const FRotator YawOnly(0.f, Current.Yaw, 0.f);
	const FVector Fwd = YawOnly.Vector();
	const FVector Right = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);
	const float L = HullHalfLength * 0.8f, W = HullHalfWidth;
	auto H = [&](const FVector& O) { return Ocean->SampleHeight(Loc.X + O.X, Loc.Y + O.Y); };
	const float Hf = H(Fwd * L), Hb = H(Fwd * -L), Hr = H(Right * W), Hl = H(Right * -W);
	const float Avg = (Hf + Hb + Hr + Hl + H(FVector::ZeroVector)) / 5.f;

	float Pitch = FMath::RadiansToDegrees(FMath::Atan2(Hf - Hb, 2.f * L)) * WaveResponse;
	// positive roll lowers the right side in Unreal
	float Roll = FMath::RadiansToDegrees(FMath::Atan2(Hl - Hr, 2.f * W)) * WaveResponse;
	if (bOpenHull)
	{
		const float Sp = FMath::Clamp(Speed / 2000.f, 0.f, 1.f);
		Pitch += 4.f * Sp;
		Roll += Steer * 10.f * Sp;
	}
	Loc.Z = FMath::FInterpTo((float)Loc.Z, Avg, DeltaSeconds, WaveDamping * 2.f);
	SetActorLocation(Loc);
	SetActorRotation(FRotator(FMath::FInterpTo((float)Current.Pitch, Pitch, DeltaSeconds, WaveDamping), Current.Yaw,
		FMath::FInterpTo((float)Current.Roll, Roll, DeltaSeconds, WaveDamping)));
}

void ARSGVesselPawn::ApplyDamage(float Amount)
{
	if (bDead)
	{
		return;
	}
	Health -= Amount * (1.f - FMath::Clamp(DamageReduction, 0.f, 0.8f));
	if (Health <= 0.f)
	{
		Health = 0.f;
		bDead = true;
	}
}

void ARSGVesselPawn::InputThrottle(float V) { if (bScripted) return; ThrottleInput = FMath::Clamp(V, -1.f, 1.f); }
void ARSGVesselPawn::InputSteer(float V) { if (bScripted) return; Steer = FMath::Clamp(V, -1.f, 1.f); }
void ARSGVesselPawn::InputLookYaw(float V)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (PC && PC->IsInputKeyDown(EKeys::MiddleMouseButton)) CameraYaw += V * 1.5f;
}
void ARSGVesselPawn::InputLookPitch(float V)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (PC && PC->IsInputKeyDown(EKeys::MiddleMouseButton)) CameraPitch = FMath::Clamp(CameraPitch + V, -55.f, -3.f);
}

void ARSGVesselPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	PlayerInputComponent->BindAxis(TEXT("Throttle"), this, &ARSGVesselPawn::InputThrottle);
	PlayerInputComponent->BindAxis(TEXT("Steer"), this, &ARSGVesselPawn::InputSteer);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &ARSGVesselPawn::InputLookYaw);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &ARSGVesselPawn::InputLookPitch);
}

void ARSGVesselPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDead)
	{
		if (!bDeathFxDone)
		{
			bDeathFxDone = true;
			Speed = 0.f;
			HideCrew();
			OnVesselDestroyed();
		}
		SinkTime += DeltaSeconds;
		TickVesselFx(DeltaSeconds);
		return;
	}

	if (bPlayerControlledVessel && !bScripted)
	{
		// engine telegraph: W/S change the setting and it holds when released
		Throttle = FMath::Clamp(Throttle + ThrottleInput * 0.8f * DeltaSeconds, -0.3f, 1.f);
	}
	const float TargetSpeed = Throttle * MaxSpeed;
	Speed = FMath::FInterpTo(Speed, TargetSpeed, DeltaSeconds, Accel / FMath::Max(200.f, MaxSpeed));
	AddActorWorldRotation(FRotator(0.f, Steer * TurnRate * DeltaSeconds, 0.f));
	AddActorWorldOffset(FRotator(0.f, GetActorRotation().Yaw, 0.f).Vector() * Speed * DeltaSeconds, true);

	ApplyWaveMotion(DeltaSeconds);
	TickVesselFx(DeltaSeconds);
	for (FRSGCrew& K : Crew)
	{
		K.Yaw += FMath::FindDeltaAngleDegrees(K.Yaw, K.WantYaw) * FMath::Min(1.f, DeltaSeconds * 6.f);
		K.Phase += DeltaSeconds;
		const float Live = 0.5f + FMath::Clamp(Speed / 2000.f, 0.f, 1.f);
		K.Comp->SetRelativeRotation(FRotator(FMath::Sin(K.Phase * 2.3f) * 1.6f * K.Sway * Live, K.Yaw, FMath::Sin(K.Phase * 1.7f + 1.f) * 1.4f * K.Sway * Live));
	}

	if (bPlayerControlledVessel)
	{
		if (BaseArmLength <= 0.f) BaseArmLength = CameraBoom->TargetArmLength;
		if (APlayerController* Keys = Cast<APlayerController>(GetController()))
		{
			const float Orbit = ((Keys->IsInputKeyDown(EKeys::C) || Keys->IsInputKeyDown(EKeys::Right)) ? 1.f : 0.f) - ((Keys->IsInputKeyDown(EKeys::Z) || Keys->IsInputKeyDown(EKeys::Left)) ? 1.f : 0.f);
			CameraYaw = FRotator::NormalizeAxis(CameraYaw + Orbit * 90.f * DeltaSeconds);
			if (Keys->IsInputKeyDown(EKeys::X)) { CameraYaw = FMath::FInterpTo(CameraYaw, 0.f, DeltaSeconds, 6.f); CameraPitch = FMath::FInterpTo(CameraPitch, -12.f, DeltaSeconds, 6.f); }
			const float Zoom = (Keys->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1.f : 0.f) - (Keys->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1.f : 0.f);
			if (Zoom != 0.f) CameraBoom->TargetArmLength = FMath::Clamp(CameraBoom->TargetArmLength * (1.f + Zoom * 0.1f), BaseArmLength * 0.5f, BaseArmLength * 1.6f);
		}
		FRotator CamRot(CameraPitch, CameraYaw, 0.f);
		if (const ARSGFx* Fx = ARSGFx::Get(GetWorld()))
		{
			const float Tm = GetWorld()->GetTimeSeconds(), A = Fx->Shake * Fx->Shake * 1.2f;
			CamRot.Pitch += FMath::PerlinNoise1D(Tm * 18.f) * A * 2.f;
			CamRot.Yaw += FMath::PerlinNoise1D(Tm * 18.f + 50.f) * A * 2.f;
		}
		CameraBoom->SetRelativeRotation(CamRot);
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (bScripted) return;
			FVector World, Dir;
			if (PC->DeprojectMousePositionToWorld(World, Dir))
			{
				const float T = FMath::Abs(Dir.Z) > 0.01f ? (GetActorLocation().Z + 80.f - World.Z) / Dir.Z : 0.f;
				AimPoint = World + Dir * FMath::Max(T, 200.f);
			}
		}
	}
}
