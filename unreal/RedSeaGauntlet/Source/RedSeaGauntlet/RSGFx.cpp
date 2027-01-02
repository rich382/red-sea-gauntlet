#include "RSGFx.h"
#include "ProceduralMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInterface.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	enum ETile { FxSpray = 4, FxWisp = 6, FxDebris = 7, FxGlow = 8, FxStreak = 9, FxStar = 10, FxMuzzle = 11, FxRing = 12, FxColumn = 13, FxJet = 14, FxFoam = 15 };
	const FLinearColor SmokeLit(0.80f, 0.78f, 0.75f, 1.f);
	const FLinearColor SprayCol(0.85f, 0.92f, 1.f, 1.f);
	const FLinearColor FireCol(1.f, 0.36f, 0.08f, 1.f);
	const FLinearColor TracerCol(1.f, 0.50f, 0.14f, 1.f);
	const FLinearColor FlareCol(1.f, 0.10f, 0.05f, 1.f);
	const FVector Wind(-140.f, -90.f, 0.f);
	constexpr float SoftGain = 2.2f;
	constexpr float FireGain = 3.2f;
	constexpr int32 MaxParts = 7000;
	float Rnd(float A, float B) { return FMath::FRandRange(A, B); }
	FVector RndDir() { return FMath::VRand(); }
	FVector UpDir(float MinZ) { FVector D = FMath::VRand(); D.Z = FMath::Abs(D.Z) + MinZ; return D.GetSafeNormal(); }
	FVector Flat(float A) { return FVector(FMath::Cos(A), FMath::Sin(A), 0.f); }
	FLinearColor WithA(FLinearColor C, float A) { C.A = A; return C; }
	FLinearColor Grey(float G, float A) { return FLinearColor(G, G * 0.96f, G * 0.92f, A); }
}

ARSGFx::ARSGFx()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("FxMesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
}

ARSGFx* ARSGFx::Get(UWorld* World)
{
	if (!World) return nullptr;
	TActorIterator<ARSGFx> It(World);
	if (It) return *It;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<ARSGFx>(FVector::ZeroVector, FRotator::ZeroRotator, P);
}

void ARSGFx::BeginPlay()
{
	Super::BeginPlay();
	const TCHAR* Paths[2] = { TEXT("/Game/Gfx/Mat/M_FxSoft2.M_FxSoft2"), TEXT("/Game/Gfx/Mat/M_FxGlow2.M_FxGlow2") };
	for (int32 I = 0; I < 2; ++I)
	{
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, Paths[I])) Mesh->SetMaterial(I, M);
		else UE_LOG(LogTemp, Error, TEXT("RSG-GFX missing %s"), Paths[I]);
	}
	for (int32 I = 0; I < 8; ++I)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent);
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetCastShadows(false);
		L->SetIntensity(0.f);
		L->SetVisibility(false);
		L->RegisterComponent();
		Lights.Add(L);
	}
	Parts.Reserve(MaxParts + 512);
}

void ARSGFx::ClearAll()
{
	Parts.Reset(); Jets.Reset(); Flashes.Reset(); Shake = 0.f;
}

FRSGParticle& ARSGFx::Add(bool bGlow, int32 Tile, const FVector& Pos, const FVector& Vel, float Life, float S0, float S1, const FLinearColor& C)
{
	if (Parts.Num() >= MaxParts) Parts.RemoveAt(0, 256);
	FRSGParticle& P = Parts.AddDefaulted_GetRef();
	P.bGlow = bGlow; P.Tile = Tile; P.Pos = Pos; P.Vel = Vel; P.Life = Life; P.Size0 = S0; P.Size1 = S1; P.Color = C;
	P.Rot = Rnd(0.f, 6.28f);
	if (bGlow) { P.Gain = 8.f; P.FadeIn = 0.f; P.FadeOut = 1.f; P.DepthFade = 40.f; P.MinPx = 0.002f; }
	else { P.Gain = SoftGain; P.DepthFade = FMath::Clamp(S1 * 0.3f, 30.f, 300.f); }
	return P;
}

FRSGParticle& ARSGFx::Puff(const FVector& Pos, const FVector& Vel, float Life, float S0, float S1, const FLinearColor& C)
{
	FRSGParticle& P = Add(false, FMath::RandRange(0, 3), Pos, Vel, Life, S0, S1, C);
	// lighting is baked from above, so keep billows roughly upright
	P.Rot = Rnd(-0.45f, 0.45f); P.Spin = Rnd(-0.12f, 0.12f); P.bFlip = FMath::RandBool();
	P.Erode0 = 0.04f; P.Erode1 = 0.45f; P.Soft = 0.45f;
	P.FadeIn = 0.08f; P.FadeOut = 0.5f;
	return P;
}

FRSGParticle& ARSGFx::Mist(const FVector& Pos, const FVector& Vel, float Life, float S0, float S1, float Alpha)
{
	FRSGParticle& P = Add(false, FxSpray + FMath::RandRange(0, 1), Pos, Vel, Life, S0, S1, WithA(SprayCol, Alpha));
	P.Spin = Rnd(-0.6f, 0.6f); P.Erode0 = 0.02f; P.Erode1 = 0.35f; P.Soft = 0.5f;
	P.FadeIn = 0.1f; P.FadeOut = 0.7f;
	return P;
}

void ARSGFx::Flash(const FVector& At, const FLinearColor& C, float Intensity, float Radius, float Life)
{
	if (Flashes.Num() >= Lights.Num() && Flashes.Num() > 0)
	{
		int32 Weak = 0;
		for (int32 I = 1; I < Flashes.Num(); ++I) if (Flashes[I].Intensity < Flashes[Weak].Intensity) Weak = I;
		if (Flashes[Weak].Intensity > Intensity) return;
		Flashes.RemoveAt(Weak);
	}
	Flashes.Add({ At, C, Intensity, Radius, 0.f, Life });
}

void ARSGFx::Tracer(const FVector& From, const FVector& To, bool bHit, float Scale)
{
	const FVector D = To - From;
	const float Dist = D.Size();
	if (Dist < 10.f) return;
	const FVector Dir = D / Dist;
	const float Speed = 30000.f;
	{
		FRSGParticle& T = Add(true, FxStreak, From, Dir * Speed, FMath::Max(0.03f, Dist / Speed), 22.f * Scale, 20.f * Scale, TracerCol);
		T.Stretch = FMath::Min(1300.f * Scale, Dist); T.Gain = 12.f; T.Heat = 0.3f; T.OnDeath = bHit ? 1 : 2; T.FadeOut = 0.f; T.MinPx = 0.003f;
	}
	{
		FRSGParticle& M = Add(true, FxMuzzle, From + Dir * 25.f * Scale, FVector::ZeroVector, 0.06f, 110.f * Scale, 150.f * Scale, FireCol);
		M.Gain = 9.f; M.Heat = 0.3f;
	}
	{
		FRSGParticle& M2 = Add(true, FxStreak, From + Dir * 110.f * Scale, Dir * 100.f, 0.05f, 50.f * Scale, 60.f * Scale, TracerCol);
		M2.Stretch = 220.f * Scale; M2.Gain = 9.f; M2.Heat = 0.3f;
	}
	if (FMath::FRand() < 0.25f)
	{
		FRSGParticle& S = Add(false, FxWisp, From + Dir * 60.f, Dir * 300.f + FVector(0, 0, 60) + Wind * 0.5f, Rnd(0.6f, 1.0f), 40.f * Scale, 160.f * Scale, WithA(SmokeLit, 0.10f));
		S.Drag = 2.5f; S.Erode1 = 0.3f; S.Soft = 0.6f;
	}
	Flash(From + Dir * 80.f, FireCol, 120.f * Scale, 1200.f, 0.06f);
}

void ARSGFx::GunShot(const FVector& From, const FVector& To, float Scale, bool bTracer, bool bFirstPerson)
{
	const FVector D = To - From;
	const float Dist = D.Size();
	if (Dist < 5.f) return;
	const FVector Dir = D / Dist;
	const bool bPellet = bFirstPerson && Scale < 0.5f;
	if (!bPellet)
	{
		FRSGParticle& M = Add(true, FxMuzzle, From + Dir * 4.f * Scale, FVector::ZeroVector, 0.05f, 16.f * Scale, 22.f * Scale, FireCol);
		M.Gain = bFirstPerson ? 3.5f : 7.f; M.Heat = 0.2f; M.DepthFade = 2.f; M.MinPx = bFirstPerson ? 0.f : 0.012f;
	}
	if (!bFirstPerson)
	{
		FRSGParticle& M2 = Add(true, FxStreak, From + Dir * 18.f * Scale, Dir * 50.f, 0.05f, 12.f * Scale, 14.f * Scale, TracerCol);
		M2.Stretch = 40.f * Scale; M2.Gain = 6.f; M2.Heat = 0.2f; M2.DepthFade = 4.f;
	}
	// seen end-on at close range a tracer only hides the target
	if (bTracer && Dist > (bFirstPerson ? 900.f : 300.f))
	{
		const float Speed = 16000.f;
		FRSGParticle& T = Add(true, FxStreak, From, Dir * Speed, Dist / Speed, bPellet ? 1.5f : 2.5f, bPellet ? 1.2f : 2.f, TracerCol);
		T.Stretch = FMath::Min(250.f, Dist); T.Gain = bFirstPerson ? 3.f : 5.f; T.Heat = 0.1f; T.OnDeath = 9; T.FadeOut = 0.f; T.MinPx = 0.0014f; T.DepthFade = 5.f;
	}
	if (bPellet) return;
	if (FMath::FRand() < (bFirstPerson ? 0.35f : 0.3f))
	{
		FRSGParticle& S = Add(false, FxWisp, From + Dir * 8.f, Dir * 60.f + FVector(0, 0, 30), Rnd(0.3f, 0.5f), 8.f * Scale, 32.f * Scale, WithA(SmokeLit, 0.06f));
		S.Drag = 2.f; S.Erode1 = 0.3f; S.Soft = 0.6f; S.DepthFade = 6.f; S.Gain = 1.f;
	}
	Flash(From + Dir * 20.f, FireCol, bFirstPerson ? 4.f : 12.f, 600.f, 0.05f);
}

void ARSGFx::BulletHit(const FVector& At, const FVector& Normal, int32 Kind)
{
	if (Kind == 2) { Splash(At, 0.35f); return; }
	const FVector O = At + Normal * 4.f;
	if (Kind == 1)
	{
		FRSGParticle& S = Puff(O, Normal * 100.f + RndDir() * 40.f, Rnd(0.18f, 0.3f), 8.f, 26.f, FLinearColor(0.22f, 0.02f, 0.015f, 0.6f));
		S.Drag = 4.f; S.DepthFade = 6.f; S.FadeIn = 0.02f; S.Gain = 1.f;
		return;
	}
	for (int32 I = 0; I < 4; ++I)
	{
		FRSGParticle& P = Add(true, FxStreak, O, (Normal + RndDir() * 0.8f).GetSafeNormal() * Rnd(250, 700), Rnd(0.1f, 0.22f), 1.8f, 1.2f, TracerCol);
		P.Stretch = 14.f; P.Acc.Z = -980.f; P.Gain = 5.f; P.MinPx = 0.0012f; P.DepthFade = 3.f;
	}
	{
		FRSGParticle& G = Add(true, FxMuzzle, O, FVector::ZeroVector, 0.05f, 10.f, 16.f, FireCol);
		G.Gain = 4.f; G.Heat = 0.2f; G.DepthFade = 3.f; G.MinPx = 0.004f;
	}
	FRSGParticle& S = Puff(O, Normal * 90.f + FVector(0, 0, 30), Rnd(0.4f, 0.7f), 10.f, 38.f, Grey(0.3f, 0.35f));
	S.Drag = 3.f; S.DepthFade = 6.f; S.Gain = 1.f;
}

void ARSGFx::Rocket(const FVector& From, const FVector& To)
{
	const FVector D = To - From;
	const float Dist = FMath::Max(100.f, (float)D.Size());
	const FVector Dir = D.GetSafeNormal();
	const float Speed = 8000.f;
	{
		FRSGParticle& R = Add(true, FxStar, From, Dir * Speed, Dist / Speed, 160.f, 140.f, FireCol);
		R.Gain = 10.f; R.Heat = 0.6f; R.Trail = 60.f; R.TrailKind = 0; R.OnDeath = 3; R.FadeOut = 0.f; R.Flicker = 0.3f; R.Rot = 0.f; R.MinPx = 0.012f;
	}
	{
		FRSGParticle& R = Add(true, FxStreak, From, Dir * Speed, Dist / Speed, 45.f, 45.f, TracerCol);
		R.Gain = 10.f; R.Stretch = 350.f; R.OnDeath = 9; R.FadeOut = 0.f;
	}
	{
		FRSGParticle& M = Add(true, FxGlow, From, FVector::ZeroVector, 0.12f, 120.f, 200.f, FireCol);
		M.Gain = 6.f;
	}
	for (int32 I = 0; I < 6; ++I)
	{
		FRSGParticle& S = Puff(From - Dir * 250.f, -Dir * Rnd(500, 1300) + RndDir() * 150.f, Rnd(0.8f, 1.4f), 50.f, Rnd(160, 240), WithA(SmokeLit, 0.22f));
		S.Drag = 2.5f; S.Acc = Wind * 0.5f;
	}
	Flash(From, FireCol, 600.f, 2500.f, 0.2f);
}

void ARSGFx::Splash(const FVector& At, float Scale)
{
	const FVector Base(At.X, At.Y, FMath::Clamp((float)At.Z, -20.f, 40.f));
	const float Sq = FMath::Sqrt(Scale);
	const int32 Cols = Scale > 1.5f ? 5 : 1;
	for (int32 I = 0; I < Cols; ++I)
	{
		const FVector O = Cols > 1 ? Flat(I * 1.256f) * 90.f * Scale : FVector::ZeroVector;
		const float H = Rnd(110, 180) * Scale;
		FRSGParticle& C = Add(false, FxColumn, Base + O - FVector(0, 0, 20), FVector(0, 0, 60 * Sq), Rnd(0.7f, 1.0f) * Sq, H * 0.5f, H, WithA(SprayCol, 0.55f));
		C.bUpright = true; C.Aspect = 1.5f; C.bFlip = FMath::RandBool(); C.Erode0 = 0.1f; C.Erode1 = 0.65f; C.Soft = 0.5f; C.FadeIn = 0.05f; C.FadeOut = 0.6f; C.DepthFade = 40.f;
	}
	for (int32 I = 0; I < 4; ++I)
	{
		const FVector V(Rnd(-120, 120) * Scale, Rnd(-120, 120) * Scale, Rnd(300, 650) * Sq);
		FRSGParticle& P = Mist(Base + FVector(0, 0, 30), V, Rnd(0.6f, 1.0f) * Sq, 35.f * Scale, 120.f * Scale, 0.35f);
		P.Acc.Z = -800.f; P.Drag = 0.8f;
	}
	FRSGParticle& F = Add(false, FxFoam, FVector(Base.X, Base.Y, Base.Z + 25), FVector::ZeroVector, 1.6f * Sq, 80.f * Scale, 220.f * Scale, WithA(SprayCol, 0.4f));
	F.bFlat = true; F.Erode0 = 0.05f; F.Erode1 = 0.5f; F.Soft = 0.4f; F.DepthFade = 25.f;
}

void ARSGFx::Sparks(const FVector& At, float Scale)
{
	for (int32 I = 0; I < 10; ++I)
	{
		FRSGParticle& P = Add(true, FxStreak, At, (RndDir() + FVector(0, 0, 0.4f)) * Rnd(400, 1200) * Scale, Rnd(0.15f, 0.4f), 10.f * Scale, 6.f * Scale, TracerCol);
		P.Stretch = 70.f * Scale; P.Acc.Z = -980.f; P.Gain = 10.f; P.MinPx = 0.0012f;
	}
	{
		FRSGParticle& G = Add(true, FxMuzzle, At, FVector::ZeroVector, 0.1f, 110.f * Scale, 170.f * Scale, FireCol);
		G.Gain = 8.f; G.Heat = 0.4f;
	}
	FRSGParticle& S = Puff(At, FVector(0, 0, 150) + RndDir() * 80.f, Rnd(1.0f, 1.8f), 50.f * Scale, 180.f * Scale, Grey(0.16f, 0.28f));
	S.Drag = 1.f; S.Heat = 0.5f; S.Cool = 0.15f;
}

void ARSGFx::Explosion(const FVector& At, float Scale, bool bOnWater)
{
	const float S = Scale;
	const float Sq = FMath::Sqrt(Scale);
	{
		FRSGParticle& Core = Add(true, FxGlow, At + FVector(0, 0, 100 * S), FVector::ZeroVector, 0.14f, 900.f * S, 1500.f * S, FLinearColor(1.f, 0.55f, 0.2f));
		Core.Gain = 4.f; Core.DepthFade = 200.f;
	}
	// main fireball: each billow burns out into soot
	for (int32 I = 0; I < 26; ++I)
	{
		const FVector D = bOnWater ? UpDir(0.15f) : (RndDir() + FVector(0, 0, 0.4f)).GetSafeNormal();
		const float Inner = FMath::FRand();
		FRSGParticle& P = Puff(At + D * 80.f * S, D * Rnd(500, 1500) * S * (1.2f - Inner * 0.6f), Rnd(2.2f, 3.8f) * Sq, 260.f * S, Rnd(520, 820) * S, Grey(Rnd(0.025f, 0.06f), 0.95f));
		P.Drag = 4.f; P.Acc = FVector(0, 0, 260) + Wind * 0.6f;
		P.Heat = Rnd(0.75f, 1.05f) + Inner * 0.2f; P.Cool = Rnd(0.7f, 1.5f) * Sq;
		P.Erode0 = 0.08f; P.Erode1 = 0.5f; P.Soft = 0.3f; P.FadeIn = 0.01f; P.FadeOut = 0.55f;
		P.Age = -Rnd(0.f, 0.12f);
	}
	// secondary bursts
	for (int32 B = 0; B < 3; ++B)
	{
		const FVector O = UpDir(0.4f) * Rnd(200, 380) * S;
		const float Delay = Rnd(0.15f, 0.45f);
		for (int32 I = 0; I < 5; ++I)
		{
			FRSGParticle& P = Puff(At + O, UpDir(0.2f) * Rnd(300, 800) * S, Rnd(1.8f, 3.f) * Sq, 180.f * S, Rnd(400, 600) * S, Grey(0.04f, 0.95f));
			P.Drag = 3.5f; P.Acc = FVector(0, 0, 300) + Wind * 0.6f; P.Heat = Rnd(0.8f, 1.f); P.Cool = Rnd(0.6f, 1.1f);
			P.Erode0 = 0.08f; P.Erode1 = 0.5f; P.Soft = 0.3f; P.FadeIn = 0.01f; P.Age = -Delay;
		}
	}
	// lingering smoke column
	for (int32 I = 0; I < 10; ++I)
	{
		FRSGParticle& P = Puff(At + RndDir() * 150.f * S + FVector(0, 0, 250 * S), (RndDir() * 180.f + FVector(0, 0, Rnd(400, 700))) * S, Rnd(3.f, 5.f), 300.f * S, Rnd(700, 1100) * S, Grey(Rnd(0.03f, 0.08f), 0.45f));
		P.Drag = 0.8f; P.Acc = FVector(0, 0, 120) + Wind * 0.8f; P.Age = -Rnd(0.2f, 0.9f); P.FadeIn = 0.12f; P.Heat = 0.45f; P.Cool = 0.8f;
	}
	// burning fragments with smoke trails
	for (int32 I = 0; I < 7; ++I)
	{
		FRSGParticle& P = Add(true, FxGlow, At, UpDir(0.7f) * Rnd(1300, 2300) * Sq, Rnd(1.0f, 1.8f), 70.f * Sq, 40.f * Sq, FireCol);
		P.Acc.Z = -980.f; P.Drag = 0.4f; P.Gain = 8.f; P.Trail = 70.f; P.TrailKind = 1; P.bDieInWater = true; P.FadeOut = 0.3f;
	}
	// debris
	for (int32 I = 0; I < 16; ++I)
	{
		const float Z = Rnd(18, 50) * Sq;
		FRSGParticle& P = Add(false, FxDebris, At, UpDir(0.6f) * Rnd(900, 2200) * Sq, Rnd(1.5f, 2.5f), Z, Z, Grey(0.03f, 1.f));
		P.Acc.Z = -980.f; P.Drag = 0.3f; P.Spin = Rnd(-12, 12); P.Soft = 0.3f; P.FadeIn = 0.f; P.FadeOut = 0.1f; P.DepthFade = 5.f; P.bDieInWater = true;
		P.Aspect = Rnd(0.6f, 1.4f);
	}
	// embers
	for (int32 I = 0; I < 22; ++I)
	{
		FRSGParticle& P = Add(true, FxStreak, At, UpDir(0.3f) * Rnd(1000, 2600) * Sq, Rnd(0.4f, 1.1f), 12.f * Sq, 6.f * Sq, TracerCol);
		P.Stretch = 110.f * Sq; P.Acc.Z = -980.f; P.Drag = 1.2f; P.Gain = 10.f; P.MinPx = 0.0012f;
	}
	if (bOnWater)
	{
		const FVector Base(At.X, At.Y, 30.f);
		FRSGParticle& R = Add(false, FxRing, Base, FVector::ZeroVector, 1.1f * Sq, 400.f * S, 2600.f * S, WithA(SprayCol, 0.28f));
		R.bFlat = true; R.Erode0 = 0.25f; R.Erode1 = 0.75f; R.Soft = 0.5f; R.FadeIn = 0.03f; R.FadeOut = 0.8f; R.DepthFade = 20.f;
		FRSGParticle& F = Add(false, FxFoam, Base, FVector::ZeroVector, 6.f, 500.f * S, 1500.f * S, WithA(SprayCol, 0.4f));
		F.bFlat = true; F.Erode0 = 0.05f; F.Erode1 = 0.6f; F.Soft = 0.4f; F.DepthFade = 20.f; F.FadeOut = 0.7f;
		for (int32 I = 0; I < 12; ++I)
		{
			const FVector D = Flat(I * 0.5236f + Rnd(-0.2f, 0.2f));
			FRSGParticle& P = Mist(Base + D * 250.f * S + FVector(0, 0, 60), (D * Rnd(700, 1300) + FVector(0, 0, Rnd(200, 700))) * Sq, Rnd(1.0f, 1.8f), 180.f * S, 500.f * S, 0.35f);
			P.Drag = 2.2f; P.Acc.Z = -500.f;
		}
	}
	Flash(At + FVector(0, 0, 350 * S), FireCol, 2200.f * S, 5000.f * S, 1.0f);
	if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const float Near = 1.f - FMath::Clamp((float)FVector::Dist(Cam->GetCameraLocation(), At) / (12000.f * Sq), 0.f, 1.f);
		Shake = FMath::Min(1.f, Shake + Near * 0.8f * Sq);
	}
}

void ARSGFx::Smoke(const FVector& At, float Scale, float Darkness)
{
	const float G = FMath::Lerp(0.55f, 0.03f, Darkness);
	FRSGParticle& P = Puff(At + RndDir() * 40.f * Scale, FVector(Rnd(-60, 60), Rnd(-60, 60), Rnd(280, 420) * Scale) + Wind, Rnd(3.f, 4.5f), 140.f * Scale, Rnd(550, 800) * Scale, Grey(G, FMath::Lerp(0.16f, 0.5f, Darkness)));
	P.Drag = 0.25f; P.Acc = Wind * 0.4f; P.Soft = 0.5f;
	if (Darkness > 0.8f)
	{
		P.Heat = 0.4f; P.Cool = 0.5f;
		for (int32 I = 0; I < 2; ++I)
		{
			FRSGParticle& F = Puff(At + FVector(Rnd(-110, 110), Rnd(-110, 110), 40) * Scale, FVector(Rnd(-40, 40), Rnd(-40, 40), Rnd(300, 500) * Scale) + Wind * 0.4f, Rnd(0.5f, 0.9f), 260.f * Scale, 130.f * Scale, Grey(0.04f, 0.9f));
			F.Heat = Rnd(0.8f, 1.05f); F.Cool = F.Life * 1.3f; F.Erode0 = 0.1f; F.Erode1 = 0.5f; F.Soft = 0.25f; F.Aspect = 1.4f; F.FadeIn = 0.1f; F.FadeOut = 0.4f; F.DepthFade = 40.f;
		}
	}
}

void ARSGFx::Spray(const FVector& At, const FVector& Vel, float Scale)
{
	FRSGParticle& P = Mist(At, Vel + RndDir() * 80.f, Rnd(0.45f, 0.8f), 50.f * Scale, 200.f * Scale, 0.22f);
	P.Acc.Z = -500.f; P.Drag = 1.2f; P.Erode0 = 0.1f; P.Soft = 0.7f; P.Aspect = 0.7f;
}

void ARSGFx::WaterJet(const FVector& From, const FVector& To, AActor* Source, AActor* Target)
{
	FJet J;
	J.From = From; J.To = To; J.Source = Source; J.Target = Target; J.Left = 1.5f; J.Clock = 0.f; J.Age = 0.f;
	J.LocalFrom = Source ? Source->GetActorTransform().InverseTransformPosition(From) : From;
	Jets.Add(J);
}

void ARSGFx::Flares(const FVector& From, const FVector& Fwd, const FVector& Inherit)
{
	const FVector F = FVector(Fwd.X, Fwd.Y, 0).GetSafeNormal();
	const FVector R(-F.Y, F.X, 0);
	for (int32 I = 0; I < 10; ++I)
	{
		const float Side = (I % 2) ? 1.f : -1.f;
		const int32 K = I / 2;
		const float Ang = FMath::DegreesToRadians(-50.f + K * 28.f + Rnd(-6, 6));
		const FVector Out = R * Side * FMath::Cos(Ang) + F * FMath::Sin(Ang);
		const FVector Start = From + R * Side * 350.f;
		const float Delay = K * 0.14f + (Side > 0 ? 0.05f : 0.f);
		const FVector V = Out * Rnd(2300, 3000) + FVector(0, 0, Rnd(1500, 2300)) + Inherit * 0.5f;
		const float Life = Rnd(3.6f, 4.6f);
		auto Make = [&](int32 Tile, float Size, float Gain, float White, const FLinearColor& C) -> FRSGParticle&
		{
			FRSGParticle& P = Add(true, Tile, Start, V, Life, Size, Size * 0.8f, C);
			P.Acc.Z = -420.f; P.Drag = 0.85f; P.Gain = Gain; P.Heat = White; P.Age = -Delay; P.FadeOut = 0.25f; P.FadeIn = 0.01f;
			P.Flicker = 0.25f; P.Rot = 0.f; P.bDieInWater = true; P.bEase = false;
			return P;
		};
		FRSGParticle& Star = Make(FxStar, 420.f, 9.f, 0.8f, FlareCol);
		Star.Trail = 45.f; Star.TrailKind = 2; Star.MinPx = 0.03f;
		Make(FxGlow, 700.f, 0.9f, 0.f, FlareCol);
		FRSGParticle& Launch = Puff(Start, Out * 300.f, 1.5f, 60.f, 300.f, WithA(SmokeLit, 0.4f));
		Launch.Age = -Delay; Launch.Drag = 2.f;
	}
	Flash(From + FVector(0, 0, 600), FLinearColor(1.f, 0.2f, 0.1f), 1500.f, 7000.f, 3.f);
}

void ARSGFx::EmitTrail(const FVector& Pos, const FVector& Vel, int32 Kind)
{
	if (Kind == 2)
	{
		FRSGParticle& S = Puff(Pos, RndDir() * 30.f + Wind * 0.4f, Rnd(1.5f, 2.4f), 40.f, Rnd(160, 240), FLinearColor(0.75f, 0.70f, 0.68f, 0.26f));
		S.Drag = 1.f; S.FadeIn = 0.04f; S.Soft = 0.55f; S.Erode1 = 0.4f; S.Heat = 0.55f; S.Cool = 0.35f; S.DepthFade = 50.f;
		FRSGParticle& G = Add(true, FxGlow, Pos, FVector::ZeroVector, 0.22f, 90.f, 40.f, FLinearColor(1.f, 0.25f, 0.08f));
		G.Gain = 5.f;
		if (FMath::FRand() < 0.18f)
		{
			FRSGParticle& E = Add(true, FxStreak, Pos, Vel * 0.3f + RndDir() * 250.f, Rnd(0.4f, 0.9f), 9.f, 5.f, FLinearColor(1.f, 0.35f, 0.15f));
			E.Stretch = 60.f; E.Acc.Z = -700.f; E.Gain = 9.f; E.MinPx = 0.0012f;
		}
	}
	else if (Kind == 1)
	{
		FRSGParticle& S = Puff(Pos, RndDir() * 30.f + Wind * 0.3f, Rnd(0.8f, 1.4f), 50.f, 180.f, Grey(0.04f, 0.6f));
		S.Heat = 0.7f; S.Cool = 0.25f; S.FadeIn = 0.02f; S.DepthFade = 40.f;
	}
	else
	{
		FRSGParticle& S = Puff(Pos, RndDir() * 40.f + Wind * 0.4f, Rnd(1.2f, 2.0f), 40.f, Rnd(160, 240), WithA(SmokeLit, 0.28f));
		S.Drag = 1.f; S.FadeIn = 0.03f; S.Soft = 0.55f; S.Heat = 0.7f; S.Cool = 0.12f; S.DepthFade = 50.f;
	}
}

void ARSGFx::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	Shake = FMath::Max(0.f, Shake - Dt * 1.8f);

	for (int32 J = Jets.Num() - 1; J >= 0; --J)
	{
		FJet& Jet = Jets[J];
		Jet.Left -= Dt; Jet.Clock += Dt; Jet.Age += Dt;
		if (Jet.Source.IsValid()) Jet.From = Jet.Source->GetActorTransform().TransformPosition(Jet.LocalFrom);
		if (Jet.Target.IsValid()) Jet.To = Jet.Target->GetActorLocation();
		const FVector From = Jet.From, To = Jet.To;
		const float Flight = FMath::Clamp((float)FVector::Dist(From, To) / 4500.f, 0.5f, 1.4f);
		const FVector V0 = (To - From) / Flight + FVector(0, 0, 0.5f * 980.f * Flight);
		const bool bLanded = Jet.Age > Flight;
		int32 Guard = 0;
		while (Jet.Clock > 0.01f && Guard++ < 8)
		{
			Jet.Clock -= 0.01f;
			const FVector V = V0 + RndDir() * 60.f;
			FRSGParticle& P = Add(false, FxJet, From + V * Jet.Clock, V, Flight, 40.f, 200.f, WithA(SprayCol, 0.5f));
			P.Stretch = FMath::Max(250.f, (float)V0.Size() * 0.09f); P.Acc.Z = -980.f; P.Erode0 = 0.02f; P.Erode1 = 0.3f; P.Soft = 0.6f; P.FadeIn = 0.02f; P.FadeOut = 0.15f;
			if (FMath::FRand() < 0.35f)
			{
				FRSGParticle& M = Mist(From, V0 + RndDir() * 160.f, Flight, 40.f, 320.f, 0.2f);
				M.Acc.Z = -980.f; M.FadeIn = 0.4f; M.FadeOut = 0.2f;
			}
			if (bLanded && FMath::FRand() < 0.06f) Splash(To + Flat(Rnd(0, 6.28f)) * Rnd(0, 200), 1.3f);
		}
		Jet.Clock = FMath::Min(Jet.Clock, 0.01f);
		if (Jet.Left <= 0.f) Jets.RemoveAt(J);
	}

	struct FEvt { FVector Pos; FVector Vel; int32 Kind; };
	TArray<FEvt> Events;
	for (int32 I = Parts.Num() - 1; I >= 0; --I)
	{
		FRSGParticle& P = Parts[I];
		P.Age += Dt;
		if (P.Age < 0.f) continue;
		if (P.Age >= P.Life)
		{
			if (P.OnDeath) Events.Add({ P.Pos + P.Vel * FMath::Max(0.f, Dt - (P.Age - P.Life)), P.Vel, P.OnDeath });
			Parts.RemoveAtSwap(I);
			continue;
		}
		const FVector Prev = P.Pos;
		P.Vel *= FMath::Exp(-P.Drag * Dt);
		P.Vel += P.Acc * Dt;
		P.Pos += P.Vel * Dt;
		P.Rot += P.Spin * Dt;
		if (P.bDieInWater && P.Pos.Z < 0.f && P.Vel.Z < 0.f)
		{
			if (P.TrailKind == 2 || FMath::FRand() < 0.3f) Events.Add({ P.Pos, P.Vel, 4 });
			Parts.RemoveAtSwap(I);
			continue;
		}
		if (P.Trail > 0.f)
		{
			const float Step = FVector::Dist(Prev, P.Pos);
			P.TrailLeft += Step;
			int32 Guard = 0;
			while (P.TrailLeft > P.Trail && Guard++ < 10)
			{
				P.TrailLeft -= P.Trail;
				Events.Add({ FMath::Lerp(P.Pos, Prev, (double)FMath::Clamp(P.TrailLeft / FMath::Max(Step, 1.f), 0.f, 1.f)), P.Vel, 10 + P.TrailKind });
			}
			P.TrailLeft = FMath::Min(P.TrailLeft, P.Trail);
		}
	}
	for (const FEvt& E : Events)
	{
		switch (E.Kind)
		{
		case 1: Sparks(E.Pos, 1.f); break;
		case 2: Splash(E.Pos, 1.f); break;
		case 3: Explosion(E.Pos, 0.8f); break;
		case 4: Splash(E.Pos, 0.6f); break;
		case 10: case 11: case 12: EmitTrail(E.Pos, E.Vel, E.Kind - 10); break;
		default: break;
		}
	}

	for (int32 I = Flashes.Num() - 1; I >= 0; --I)
	{
		Flashes[I].Age += Dt;
		if (Flashes[I].Age >= Flashes[I].Life) Flashes.RemoveAt(I);
	}
	for (int32 I = 0; I < Lights.Num(); ++I)
	{
		UPointLightComponent* L = Lights[I];
		if (Flashes.IsValidIndex(I))
		{
			const FFlash& F = Flashes[I];
			const float K = 1.f - F.Age / F.Life;
			L->SetWorldLocation(F.Pos);
			L->SetLightColor(F.Color);
			L->SetAttenuationRadius(F.Radius);
			L->SetIntensity(F.Intensity * K * K);
			L->SetVisibility(true);
		}
		else if (L->IsVisible())
		{
			L->SetVisibility(false);
		}
	}

	APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Cam) return;
	const FRotationMatrix M(Cam->GetCameraRotation());
	BuildSection(0, false, Cam->GetCameraLocation(), M.GetUnitAxis(EAxis::Y), M.GetUnitAxis(EAxis::Z));
	BuildSection(1, true, Cam->GetCameraLocation(), M.GetUnitAxis(EAxis::Y), M.GetUnitAxis(EAxis::Z));
}

void ARSGFx::BuildSection(int32 Section, bool bGlow, const FVector& Cam, const FVector& Right, const FVector& Up)
{
	TArray<int32> Order;
	for (int32 I = 0; I < Parts.Num(); ++I) if (Parts[I].bGlow == bGlow && Parts[I].Age >= 0.f) Order.Add(I);
	if (Order.Num() == 0)
	{
		Mesh->ClearMeshSection(Section);
		return;
	}
	if (!bGlow)
	{
		Order.Sort([this, &Cam](int32 A, int32 B)
		{
			const FRSGParticle& Pa = Parts[A]; const FRSGParticle& Pb = Parts[B];
			if (Pa.bFlat != Pb.bFlat) return Pa.bFlat;
			return FVector::DistSquared(Pa.Pos, Cam) > FVector::DistSquared(Pb.Pos, Cam);
		});
	}
	const int32 Num = Order.Num();
	TArray<FVector> V; TArray<int32> Idx; TArray<FVector> N; TArray<FVector2D> UV0, UV1, UV2, UV3; TArray<FColor> C; TArray<FProcMeshTangent> Tan;
	V.Reserve(Num * 4); Idx.Reserve(Num * 6); UV0.Reserve(Num * 4); UV1.Reserve(Num * 4); UV2.Reserve(Num * 4); UV3.Reserve(Num * 4); C.Reserve(Num * 4);
	N.Init(FVector::UpVector, Num * 4);
	for (int32 I : Order)
	{
		const FRSGParticle& P = Parts[I];
		const float T = FMath::Clamp(P.Age / P.Life, 0.f, 1.f);
		const float E = P.bEase ? 1.f - (1.f - T) * (1.f - T) * (1.f - T) : T;
		float Size = FMath::Lerp(P.Size0, P.Size1, E);
		const FVector ToCam = Cam - P.Pos;
		const float Dist = ToCam.Size();
		float Alpha = P.Color.A;
		if (P.FadeIn > 0.f) Alpha *= FMath::Min(1.f, T / P.FadeIn);
		if (P.FadeOut > 0.f) Alpha *= FMath::Min(1.f, (1.f - T) / P.FadeOut);
		if (!bGlow && P.DepthFade > 8.f) Alpha *= FMath::Clamp((Dist - 100.f - Size * 0.3f) / FMath::Max(400.f, Size * 1.5f), 0.f, 1.f);
		float Gain = P.Gain;
		if (P.Flicker > 0.f)
		{
			const float Fl = FMath::Sin(Clock * 37.f + P.Life * 91.f) * 0.6f + FMath::Sin(Clock * 23.f + P.Life * 13.f) * 0.4f;
			Gain *= 1.f + P.Flicker * Fl; Size *= 1.f + P.Flicker * 0.4f * Fl;
		}
		if (P.MinPx > 0.f) Size = FMath::Max(Size, Dist * P.MinPx);
		float Heat = P.Heat;
		if (!bGlow && Heat > 0.f)
		{
			const float K = FMath::Max(0.f, 1.f - P.Age / P.Cool);
			Heat *= K * (0.6f + 0.4f * K);
		}

		FVector Ax, Ay, Ctr = P.Pos;
		if (P.Stretch > 0.f)
		{
			const FVector Dir = P.Vel.GetSafeNormal();
			const float Len = P.OnDeath ? FMath::Min(P.Stretch, (float)P.Vel.Size() * P.Age + 50.f) : P.Stretch;
			Ax = Dir * Len * 0.5f;
			Ay = FVector::CrossProduct(Dir, ToCam).GetSafeNormal() * Size * 0.5f;
			if (P.OnDeath) Ctr -= Ax;
		}
		else if (P.bUpright)
		{
			const FVector Side = FVector::CrossProduct(FVector::UpVector, ToCam).GetSafeNormal();
			Ax = Side * Size * 0.5f; Ay = FVector::UpVector * Size * P.Aspect * 0.5f;
			Ctr += Ay;
		}
		else
		{
			const float Sn = FMath::Sin(P.Rot), Cs = FMath::Cos(P.Rot);
			const FVector R = P.bFlat ? FVector::ForwardVector : Right;
			const FVector U = P.bFlat ? FVector::RightVector : Up;
			Ax = (R * Cs + U * Sn) * Size * 0.5f;
			Ay = (U * Cs - R * Sn) * Size * P.Aspect * 0.5f;
		}
		const int32 B = V.Num();
		V.Append({ Ctr - Ax - Ay, Ctr + Ax - Ay, Ctr + Ax + Ay, Ctr - Ax + Ay });
		const float Pad = 0.004f;
		const float Tu = (P.Tile % 4) * 0.25f, Tv = (P.Tile / 4) * 0.25f;
		float U0 = Tu + Pad, U1 = Tu + 0.25f - Pad;
		const float V0 = Tv + Pad, V1 = Tv + 0.25f - Pad;
		if (P.bFlip) Swap(U0, U1);
		UV0.Append({ FVector2D(U0, V1), FVector2D(U1, V1), FVector2D(U1, V0), FVector2D(U0, V0) });
		Idx.Append({ B, B + 1, B + 2, B, B + 2, B + 3 });
		const FColor Col = WithA(P.Color, Alpha).ToFColor(false);
		const FVector2D A1(Heat, Gain), A2(FMath::Lerp(P.Erode0, P.Erode1, T), P.Soft), A3(P.DepthFade, FireGain);
		for (int32 K = 0; K < 4; ++K)
		{
			UV1.Add(A1); UV2.Add(A2); UV3.Add(A3); C.Add(Col);
		}
	}
	Mesh->CreateMeshSection(Section, V, Idx, N, UV0, UV1, UV2, UV3, C, Tan, false);
}
