#include "RSGOceanActor.h"
#include "RSGWaveTable.h"
#include "RSGVesselPawn.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"

ARSGOceanActor::ARSGOceanActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("OceanMesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetBoundsScale(1.5f);
	Coast = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Coast"));
	Coast->SetupAttachment(Root);
	Coast->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Coast->SetCastShadow(false);
}

void ARSGOceanActor::BeginPlay()
{
	Super::BeginPlay();
	SetActorLocation(FVector::ZeroVector);
	BuildGrid();
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Gfx/Mat/M_Ocean2.M_Ocean2")))
	{
		OceanMid = UMaterialInstanceDynamic::Create(Base, this);
		Mesh->SetMaterial(0, OceanMid);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("RSG-GFX missing M_Ocean2"));
	}
	if (UStaticMesh* C = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Gfx/Mesh/SM_Coast_F.SM_Coast_F")))
	{
		Coast->SetStaticMesh(C);
	}
}

void ARSGOceanActor::BuildGrid()
{
	// Radial grid centred on the camera: ~0.6 m spacing near the eye, reaching 40 km.
	const int32 Segs = 256;
	TArray<float> Radii;
	Radii.Add(0.f);
	float R = 40.f;
	while (R < 4000000.f)
	{
		Radii.Add(R);
		R += FMath::Max(45.f, R * 0.028f);
	}
	Radii.Add(4000000.f);

	TArray<FVector> V;
	TArray<FVector> N;
	TArray<int32> Idx;
	TArray<FVector2D> UV;
	TArray<FLinearColor> Col;
	TArray<FProcMeshTangent> Tan;
	V.Reserve(Radii.Num() * Segs);
	for (int32 Ring = 0; Ring < Radii.Num(); ++Ring)
	{
		for (int32 S = 0; S < Segs; ++S)
		{
			const float A = 2.f * PI * S / Segs;
			V.Add(FVector(FMath::Cos(A) * Radii[Ring], FMath::Sin(A) * Radii[Ring], 0.f));
		}
	}
	N.Init(FVector::UpVector, V.Num());
	for (int32 Ring = 0; Ring + 1 < Radii.Num(); ++Ring)
	{
		for (int32 S = 0; S < Segs; ++S)
		{
			const int32 A = Ring * Segs + S;
			const int32 B = Ring * Segs + (S + 1) % Segs;
			const int32 C = A + Segs;
			const int32 D = B + Segs;
			Idx.Append({ A, B, C, B, D, C });
		}
	}
	Mesh->CreateMeshSection_LinearColor(0, V, Idx, N, UV, Col, Tan, false);
}

float ARSGOceanActor::SampleHeight(float X, float Y, FVector* OutNormal) const
{
	float H = 0.f, Gx = 0.f, Gy = 0.f;
	for (const auto& W : RSGWaves)
	{
		const float Ph = (W[0] * X + W[1] * Y) * W[2] - TimeSeconds * W[4] + W[5];
		float Sn, Cs;
		FMath::SinCos(&Sn, &Cs, Ph);
		H += W[3] * Sn;
		Gx += W[0] * W[3] * W[2] * Cs;
		Gy += W[1] * W[3] * W[2] * Cs;
	}
	if (OutNormal)
	{
		*OutNormal = FVector(-Gx, -Gy, 1.f).GetSafeNormal();
	}
	return H * WaveScale;
}

void ARSGOceanActor::Follow(const FVector& WorldLocation)
{
	Mesh->SetWorldLocation(FVector(WorldLocation.X, WorldLocation.Y, 0.0));
}

void ARSGOceanActor::PushVessels(const FVector& CamLoc)
{
	TArray<ARSGVesselPawn*> List;
	for (TActorIterator<ARSGVesselPawn> It(GetWorld()); It; ++It)
	{
		if (IsValid(*It) && !It->IsHidden())
		{
			List.Add(*It);
		}
	}
	List.Sort([&CamLoc](const ARSGVesselPawn& L, const ARSGVesselPawn& R)
	{
		return FVector::DistSquared2D(L.GetActorLocation(), CamLoc) < FVector::DistSquared2D(R.GetActorLocation(), CamLoc);
	});
	for (int32 I = 0; I < MaxVessels; ++I)
	{
		FLinearColor A(0, 0, 0, 0), B(0, 0, 0, 0);
		if (List.IsValidIndex(I))
		{
			const ARSGVesselPawn* P = List[I];
			const FVector Loc = P->GetActorLocation();
			const float Yaw = FMath::DegreesToRadians(P->GetActorRotation().Yaw);
			const float Sp = P->bDead ? 0.f : FMath::Clamp(FMath::Abs(P->Speed) / 1400.f, 0.f, 1.f);
			A = FLinearColor(Loc.X, Loc.Y, FMath::Cos(Yaw), FMath::Sin(Yaw));
			B = FLinearColor(P->HullHalfLength, P->HullHalfWidth, Sp, P->bOpenHull ? 1.f : 0.f);
		}
		OceanMid->SetVectorParameterValue(FName(*FString::Printf(TEXT("A%d"), I)), A);
		OceanMid->SetVectorParameterValue(FName(*FString::Printf(TEXT("B%d"), I)), B);
	}
}

void ARSGOceanActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TimeSeconds += DeltaSeconds;
	FVector CamLoc = FVector::ZeroVector;
	if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		CamLoc = Cam->GetCameraLocation();
	}
	Follow(CamLoc);
	if (OceanMid)
	{
		OceanMid->SetScalarParameterValue(TEXT("T"), TimeSeconds);
		PushVessels(CamLoc);
	}
}
