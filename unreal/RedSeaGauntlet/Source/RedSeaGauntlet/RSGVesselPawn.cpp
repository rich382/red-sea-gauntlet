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
	Health -= Amount;
	if (Health <= 0.f)
	{
		Health = 0.f;
		bDead = true;
	}
}

void ARSGVesselPawn::InputThrottle(float V) { if (bScripted) return; Throttle = FMath::Clamp(V, -1.f, 1.f); }
void ARSGVesselPawn::InputSteer(float V) { if (bScripted) return; Steer = FMath::Clamp(V, -1.f, 1.f); }
void ARSGVesselPawn::InputLookYaw(float V) { CameraYaw += V; }
void ARSGVesselPawn::InputLookPitch(float V) { CameraPitch = FMath::Clamp(CameraPitch + V, -55.f, 18.f); }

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
			OnVesselDestroyed();
		}
		SinkTime += DeltaSeconds;
		TickVesselFx(DeltaSeconds);
		return;
	}

	const float TargetSpeed = Throttle * MaxSpeed;
	Speed = FMath::FInterpTo(Speed, TargetSpeed, DeltaSeconds, Accel / FMath::Max(200.f, MaxSpeed));
	AddActorWorldRotation(FRotator(0.f, Steer * TurnRate * DeltaSeconds, 0.f));
	AddActorWorldOffset(FRotator(0.f, GetActorRotation().Yaw, 0.f).Vector() * Speed * DeltaSeconds, true);

	ApplyWaveMotion(DeltaSeconds);
	TickVesselFx(DeltaSeconds);

	if (bPlayerControlledVessel)
	{
		CameraBoom->SetRelativeRotation(FRotator(CameraPitch, CameraYaw, 0.f));
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			FVector World, Dir;
			if (PC->DeprojectMousePositionToWorld(World, Dir))
			{
				const float T = FMath::Abs(Dir.Z) > 0.01f ? (GetActorLocation().Z + 80.f - World.Z) / Dir.Z : 0.f;
				AimPoint = World + Dir * FMath::Max(T, 200.f);
			}
		}
	}
}
