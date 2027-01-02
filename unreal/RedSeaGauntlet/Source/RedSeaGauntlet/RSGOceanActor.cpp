#include "RSGOceanActor.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Kismet/GameplayStatics.h"

ARSGOceanActor::ARSGOceanActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("OceanMesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->bUseAsyncCooking = true;
	Mesh->SetCastShadow(false);
	Mesh->SetBoundsScale(2.f);

	auto AddWave = [this](float Dx, float Dy, float Steep, float Len, float Spd)
	{
		FRGWave W;
		W.Dir = FVector2D(Dx, Dy).GetSafeNormal();
		W.Steepness = Steep;
		W.Wavelength = Len;
		W.Speed = Spd;
		Waves.Add(W);
	};
	AddWave(0.84f, 0.54f, 0.085f, 7200.f, 1.02f);
	AddWave(0.28f, 0.96f, 0.070f, 4800.f, 1.18f);
	AddWave(-0.74f, 0.67f, 0.055f, 2900.f, 1.38f);
	AddWave(0.93f, -0.36f, 0.044f, 1800.f, 1.58f);
	AddWave(-0.38f, -0.92f, 0.034f, 1200.f, 1.85f);
}

void ARSGOceanActor::BeginPlay()
{
	Super::BeginPlay();
	BuildGrid();

	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_RedSeaOcean.M_RedSeaOcean"));
	if (!Base)
	{
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Water/Materials/WaterSurface/Water_Material_Ocean.Water_Material_Ocean"));
	}
	if (!Base)
	{
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
	}
	if (Base)
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
		Mid->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.01f, 0.12f, 0.22f));
		Mid->SetScalarParameterValue(TEXT("Roughness"), 0.08f);
		Mid->SetScalarParameterValue(TEXT("Metallic"), 0.02f);
		Mesh->SetMaterial(0, Mid);
	}
}

void ARSGOceanActor::BuildGrid()
{
	RestPositions.Reset();
	UVs.Reset();
	Indices.Reset();
	Colors.Reset();
	const int32 Verts = GridRes + 1;
	const float Half = GridSize * 0.5f;
	const float Step = GridSize / GridRes;
	for (int32 Y = 0; Y < Verts; ++Y)
	{
		for (int32 X = 0; X < Verts; ++X)
		{
			const float Px = -Half + X * Step;
			const float Py = -Half + Y * Step;
			RestPositions.Add(FVector(Px, Py, 0.f));
			UVs.Add(FVector2D(X / float(GridRes) * 40.f, Y / float(GridRes) * 40.f));
			Colors.Add(FLinearColor(0.02f, 0.18f, 0.28f));
		}
	}
	for (int32 Y = 0; Y < GridRes; ++Y)
	{
		for (int32 X = 0; X < GridRes; ++X)
		{
			const int32 I = Y * Verts + X;
			Indices.Add(I);
			Indices.Add(I + Verts);
			Indices.Add(I + 1);
			Indices.Add(I + 1);
			Indices.Add(I + Verts);
			Indices.Add(I + Verts + 1);
		}
	}
	Vertices = RestPositions;
	Normals.Init(FVector::UpVector, Vertices.Num());
	TArray<FProcMeshTangent> Tangents;
	Mesh->CreateMeshSection_LinearColor(0, Vertices, Indices, Normals, UVs, Colors, Tangents, false);
}

float ARSGOceanActor::SampleHeight(float X, float Y, FVector* OutNormal) const
{
	float Height = 0.f;
	float Dx = 0.f;
	float Dy = 0.f;
	for (const FRGWave& W : Waves)
	{
		const float K = 2.f * PI / W.Wavelength;
		const float C = FMath::Sqrt(981.f / K) * W.Speed;
		const float A = (W.Steepness / K) * WaveScale;
		const float Phase = K * (FVector2D::DotProduct(W.Dir, FVector2D(X, Y)) - C * TimeSeconds);
		Height += A * FMath::Sin(Phase);
		const float Slope = A * K * FMath::Cos(Phase);
		Dx += Slope * W.Dir.X;
		Dy += Slope * W.Dir.Y;
	}
	if (OutNormal)
	{
		*OutNormal = FVector(-Dx, -Dy, 1.f).GetSafeNormal();
	}
	return Height;
}

void ARSGOceanActor::Displace()
{
	const FVector Origin = GetActorLocation();
	for (int32 I = 0; I < RestPositions.Num(); ++I)
	{
		const float Wx = Origin.X + RestPositions[I].X;
		const float Wy = Origin.Y + RestPositions[I].Y;
		FVector N;
		const float H = SampleHeight(Wx, Wy, &N);
		Vertices[I] = FVector(RestPositions[I].X, RestPositions[I].Y, H);
		Normals[I] = N;
		const float Foam = FMath::Clamp((H - 40.f) / 90.f, 0.f, 1.f);
		Colors[I] = FLinearColor(0.01f + Foam * 0.55f, 0.10f + Foam * 0.55f, 0.20f + Foam * 0.45f);
	}
	TArray<FProcMeshTangent> Tangents;
	Mesh->UpdateMeshSection_LinearColor(0, Vertices, Normals, UVs, Colors, Tangents);
}

void ARSGOceanActor::Follow(const FVector& WorldLocation)
{
	SetActorLocation(FVector(WorldLocation.X, WorldLocation.Y, 0.f));
}

void ARSGOceanActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TimeSeconds += DeltaSeconds;
	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Follow(Pawn->GetActorLocation());
	}
	Displace();
}
