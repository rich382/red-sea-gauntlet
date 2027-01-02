#include "RSGVesselPawn.h"
#include "RSGOceanActor.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"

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
	CameraBoom->SetRelativeRotation(FRotator(-14.f, 180.f, 0.f));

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

void ARSGVesselPawn::ApplyWaveMotion(float DeltaSeconds)
{
	FVector Loc = GetActorLocation();
	float Height = 0.f;
	FVector Normal = FVector::UpVector;
	if (Ocean.IsValid())
	{
		Height = Ocean->SampleHeight(Loc.X, Loc.Y, &Normal);
	}
	Loc.Z = FMath::FInterpTo(Loc.Z, Height + 40.f, DeltaSeconds, 4.5f);
	SetActorLocation(Loc);

	const FRotator Current = GetActorRotation();
	const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(-Normal.X, Normal.Z)) * 0.55f;
	const float Roll = FMath::RadiansToDegrees(FMath::Atan2(Normal.Y, Normal.Z)) * 0.55f;
	SetActorRotation(FRotator(Pitch, Current.Yaw, Roll));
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

void ARSGVesselPawn::InputThrottle(float V) { Throttle = FMath::Clamp(V, -1.f, 1.f); }
void ARSGVesselPawn::InputSteer(float V) { Steer = FMath::Clamp(V, -1.f, 1.f); }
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
		return;
	}

	const float TargetSpeed = Throttle * MaxSpeed;
	Speed = FMath::FInterpTo(Speed, TargetSpeed, DeltaSeconds, Accel / FMath::Max(200.f, MaxSpeed));
	AddActorWorldRotation(FRotator(0.f, Steer * TurnRate * DeltaSeconds, 0.f));
	AddActorWorldOffset(GetActorForwardVector() * Speed * DeltaSeconds, true);

	ApplyWaveMotion(DeltaSeconds);

	if (bPlayerControlledVessel)
	{
		CameraBoom->SetRelativeRotation(FRotator(CameraPitch, 180.f + CameraYaw, 0.f));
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
