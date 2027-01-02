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
	const FLinearColor SmokeLit(0.85f, 0.82f, 0.78f, 1.f);
	const FLinearColor SprayCol(0.92f, 0.96f, 1.f, 1.f);
	const FLinearColor FireCol(1.f, 0.30f, 0.05f, 1.f);
	const FLinearColor TracerCol(1.f, 0.48f, 0.12f, 1.f);
	constexpr float SoftGain = 2.0f;
	constexpr int32 MaxParts = 6000;
	float Rnd(float A, float B) { return FMath::FRandRange(A, B); }
	FVector RndDir() { return FMath::VRand(); }
	FLinearColor WithA(FLinearColor C, float A) { C.A = A; return C; }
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
	const TCHAR* Paths[2] = { TEXT("/Game/Gfx/Mat/M_FxSoft.M_FxSoft"), TEXT("/Game/Gfx/Mat/M_FxGlow.M_FxGlow") };
	for (int32 I = 0; I < 2; ++I)
	{
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, Paths[I])) Mesh->SetMaterial(I, M);
		else UE_LOG(LogTemp, Error, TEXT("RSG-GFX missing %s"), Paths[I]);
	}
	for (int32 I = 0; I < 6; ++I)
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
	Parts.Reserve(MaxParts + 256);
}

void ARSGFx::ClearAll()
{
	Parts.Reset(); Jets.Reset(); Flashes.Reset();
}

FRSGParticle& ARSGFx::Add(bool bGlow, const FVector& Pos, const FVector& Vel, float Life, float S0, float S1, const FLinearColor& C)
{
	if (Parts.Num() >= MaxParts) Parts.RemoveAt(0, 256);
	FRSGParticle& P = Parts.AddDefaulted_GetRef();
	P.bGlow = bGlow; P.Pos = Pos; P.Vel = Vel; P.Life = Life; P.Size0 = S0; P.Size1 = S1; P.Color = C;
	P.Rot = Rnd(0.f, 6.28f); P.Spin = Rnd(-0.8f, 0.8f);
	P.Gain = bGlow ? 12.f : SoftGain;
	return P;
}

void ARSGFx::Flash(const FVector& At, const FLinearColor& C, float Intensity, float Radius, float Life)
{
	if (Flashes.Num() >= Lights.Num() && Flashes.Num() > 0) Flashes.RemoveAt(0);
	Flashes.Add({ At, C, Intensity, Radius, 0.f, Life });
}

void ARSGFx::Tracer(const FVector& From, const FVector& To, bool bHit, float Scale)
{
	const FVector D = To - From;
	const float Dist = D.Size();
	if (Dist < 10.f) return;
	const FVector Dir = D / Dist;
	const float Speed = 32000.f;
	FRSGParticle& T = Add(true, From, Dir * Speed, FMath::Max(0.03f, Dist / Speed), 14.f * Scale, 12.f * Scale, TracerCol);
	T.Stretch = FMath::Min(1100.f * Scale, Dist); T.Gain = 14.f; T.OnDeath = bHit ? 1 : 2;

	FRSGParticle& M = Add(true, From + Dir * 30.f, FVector::ZeroVector, 0.06f, 90.f * Scale, 130.f * Scale, FireCol);
	M.Shape = 1.f; M.Gain = 10.f;
	FRSGParticle& M2 = Add(true, From + Dir * 60.f, Dir * 100.f, 0.05f, 35.f * Scale, 45.f * Scale, TracerCol);
	M2.Stretch = 160.f * Scale; M2.Gain = 10.f;
	FRSGParticle& S = Add(false, From + Dir * 50.f, Dir * 250.f + FVector(0, 0, 60), Rnd(0.8f, 1.4f), 40.f * Scale, 220.f * Scale, WithA(SmokeLit, 0.12f));
	S.Drag = 2.5f;
	Flash(From + Dir * 80.f, FireCol, 120.f * Scale, 1200.f, 0.06f);
}

void ARSGFx::Rocket(const FVector& From, const FVector& To)
{
	const FVector D = To - From;
	const float Dist = FMath::Max(100.f, (float)D.Size());
	FRSGParticle& R = Add(true, From, D.GetSafeNormal() * 9000.f, Dist / 9000.f, 70.f, 60.f, FireCol);
	R.Gain = 30.f; R.Trail = 0.012f; R.OnDeath = 3;
	for (int32 I = 0; I < 8; ++I)
	{
		FRSGParticle& S = Add(false, From, -D.GetSafeNormal() * Rnd(300, 900) + RndDir() * 150.f, Rnd(1.2f, 2.2f), 60.f, 380.f, WithA(SmokeLit, 0.35f));
		S.Drag = 2.f;
	}
}

void ARSGFx::Splash(const FVector& At, float Scale)
{
	const FVector Base(At.X, At.Y, FMath::Max(0.0, At.Z));
	for (int32 I = 0; I < 6; ++I)
	{
		const FVector V(Rnd(-90, 90) * Scale, Rnd(-90, 90) * Scale, Rnd(300, 750) * FMath::Sqrt(Scale));
		FRSGParticle& P = Add(false, Base, V, Rnd(0.6f, 1.0f), 35.f * Scale, 130.f * Scale, WithA(SprayCol, 0.55f));
		P.Shape = 1.f; P.Gravity = 900.f; P.Drag = 0.8f;
	}
	FRSGParticle& F = Add(false, Base + FVector(0, 0, 30), FVector(0, 0, 40), 1.0f, 80.f * Scale, 200.f * Scale, WithA(SprayCol, 0.25f));
	F.Shape = 0.5f;
}

void ARSGFx::Sparks(const FVector& At, float Scale)
{
	for (int32 I = 0; I < 9; ++I)
	{
		FRSGParticle& P = Add(true, At, (RndDir() + FVector(0, 0, 0.4f)) * Rnd(400, 1100) * Scale, Rnd(0.15f, 0.35f), 7.f * Scale, 4.f * Scale, TracerCol);
		P.Stretch = 50.f * Scale; P.Gravity = 980.f; P.Gain = 12.f;
	}
	FRSGParticle& G = Add(true, At, FVector::ZeroVector, 0.12f, 120.f * Scale, 200.f * Scale, FireCol);
	G.Shape = 1.f; G.Gain = 8.f;
	FRSGParticle& S = Add(false, At, FVector(0, 0, 150), 1.5f, 60.f * Scale, 300.f * Scale, FLinearColor(0.25f, 0.23f, 0.22f, 0.4f));
	S.Drag = 1.f;
}

void ARSGFx::Explosion(const FVector& At, float Scale)
{
	FRSGParticle& Core = Add(true, At, FVector::ZeroVector, 0.18f, 400.f * Scale, 700.f * Scale, FLinearColor(1.f, 0.55f, 0.2f));
	Core.Gain = 8.f;
	for (int32 I = 0; I < 22; ++I)
	{
		const float Hot = FMath::FRand();
		FRSGParticle& P = Add(true, At + RndDir() * 100.f * Scale, (RndDir() * 0.7f + FVector(0, 0, 0.6f)) * Rnd(200, 800) * Scale, Rnd(0.5f, 1.2f), 300.f * Scale, Rnd(550, 850) * Scale, FMath::Lerp(FLinearColor(0.9f, 0.16f, 0.02f), FLinearColor(1.f, 0.5f, 0.12f), Hot));
		P.Shape = 1.f; P.Drag = 3.f; P.Gain = 1.5f + 2.5f * Hot;
	}
	for (int32 I = 0; I < 18; ++I)
	{
		const float G = Rnd(0.04f, 0.12f);
		FRSGParticle& P = Add(false, At + RndDir() * 150.f * Scale, (RndDir() * 500.f + FVector(0, 0, 450)) * Scale, Rnd(2.5f, 5.f), 250.f * Scale, 1000.f * Scale, FLinearColor(G, G * 0.95f, G * 0.9f, 0.7f));
		P.Drag = 1.4f; P.Gravity = -80.f;
	}
	for (int32 I = 0; I < 24; ++I)
	{
		FRSGParticle& P = Add(true, At, (RndDir() + FVector(0, 0, 0.8f)) * Rnd(1200, 3000) * Scale, Rnd(0.6f, 1.4f), 10.f * Scale, 6.f * Scale, TracerCol);
		P.Stretch = 100.f * Scale; P.Gravity = 980.f; P.Gain = 12.f;
	}
	Flash(At + FVector(0, 0, 300), FireCol, 2500.f * Scale, 5000.f * Scale, 0.8f);
}

void ARSGFx::Smoke(const FVector& At, float Scale, float Darkness)
{
	const float G = FMath::Lerp(0.7f, 0.05f, Darkness);
	FRSGParticle& P = Add(false, At + RndDir() * 40.f * Scale, FVector(Rnd(-60, 60) - 120, Rnd(-60, 60) - 80, Rnd(250, 380) * Scale), Rnd(3.f, 5.f), 120.f * Scale, 700.f * Scale, FLinearColor(G, G * 0.96f, G * 0.92f, FMath::Lerp(0.18f, 0.6f, Darkness)));
	P.Drag = 0.3f;
	if (Darkness > 0.8f && FMath::FRand() < 0.6f)
	{
		FRSGParticle& F = Add(true, At + RndDir() * 60.f * Scale, FVector(0, 0, 300 * Scale), Rnd(0.3f, 0.6f), 160.f * Scale, 60.f * Scale, FireCol);
		F.Shape = 1.f; F.Gain = 4.f;
	}
}

void ARSGFx::Spray(const FVector& At, const FVector& Vel, float Scale)
{
	FRSGParticle& P = Add(false, At, Vel + RndDir() * 80.f, Rnd(0.5f, 0.9f), 40.f * Scale, 170.f * Scale, WithA(SprayCol, 0.3f));
	P.Shape = 0.6f; P.Gravity = 500.f; P.Drag = 1.2f;
}

void ARSGFx::WaterJet(const FVector& From, const FVector& To)
{
	Jets.Add({ From, To, 1.4f, 0.f });
}

void ARSGFx::Flares(const FVector& From)
{
	for (int32 I = 0; I < 8; ++I)
	{
		const float A = I * PI / 4.f + Rnd(-0.2f, 0.2f);
		FRSGParticle& P = Add(true, From, FVector(FMath::Cos(A) * 2600.f, FMath::Sin(A) * 2600.f, Rnd(1200, 2000)), Rnd(3.5f, 4.5f), 380.f, 240.f, FLinearColor(1.f, 0.3f, 0.15f));
		P.Gravity = 350.f; P.Drag = 0.9f; P.Gain = 10.f; P.Trail = 0.03f;
	}
	Flash(From, FLinearColor(1.f, 0.35f, 0.2f), 2000.f, 8000.f, 2.f);
}

void ARSGFx::Tick(float Dt)
{
	Super::Tick(Dt);

	for (int32 J = Jets.Num() - 1; J >= 0; --J)
	{
		FJet& Jet = Jets[J];
		Jet.Left -= Dt; Jet.Clock += Dt;
		const float Flight = 1.1f;
		const FVector V0 = (Jet.To - Jet.From) / Flight + FVector(0, 0, 0.5f * 980.f * Flight);
		while (Jet.Clock > 0.012f)
		{
			Jet.Clock -= 0.012f;
			FRSGParticle& P = Add(false, Jet.From, V0 + RndDir() * 120.f, Flight, 40.f, 260.f, WithA(SprayCol, 0.6f));
			P.Shape = 0.7f; P.Gravity = 980.f;
			if (FMath::FRand() < 0.08f) P.OnDeath = 2;
		}
		if (Jet.Left <= 0.f) Jets.RemoveAt(J);
	}

	struct FEvt { FVector Pos; int32 Kind; };
	TArray<FEvt> Events;
	for (int32 I = Parts.Num() - 1; I >= 0; --I)
	{
		FRSGParticle& P = Parts[I];
		P.Age += Dt;
		if (P.Age >= P.Life)
		{
			if (P.OnDeath) Events.Add({ P.Pos + P.Vel * FMath::Max(0.f, Dt - (P.Age - P.Life)), P.OnDeath });
			Parts.RemoveAtSwap(I);
			continue;
		}
		P.Vel *= FMath::Max(0.f, 1.f - P.Drag * Dt);
		P.Vel.Z -= P.Gravity * Dt;
		P.Pos += P.Vel * Dt;
		P.Rot += P.Spin * Dt;
		if (P.Trail > 0.f)
		{
			P.TrailClock += Dt;
			int32 Guard = 0;
			while (P.TrailClock > P.Trail && Guard++ < 6)
			{
				P.TrailClock -= P.Trail;
				Events.Add({ P.Pos - P.Vel * P.TrailClock, 10 });
			}
		}
	}
	for (const FEvt& E : Events)
	{
		switch (E.Kind)
		{
		case 1: Sparks(E.Pos, 1.f); break;
		case 2: Splash(E.Pos, 1.f); break;
		case 3: Explosion(E.Pos, 1.f); break;
		default:
		{
			FRSGParticle& S = Add(false, E.Pos, RndDir() * 40.f, Rnd(1.f, 1.8f), 40.f, 200.f, WithA(SmokeLit, 0.3f));
			S.Drag = 1.f;
		}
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
			L->SetWorldLocation(F.Pos);
			L->SetLightColor(F.Color);
			L->SetAttenuationRadius(F.Radius);
			L->SetIntensity(F.Intensity * (1.f - F.Age / F.Life));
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
	for (int32 I = 0; I < Parts.Num(); ++I) if (Parts[I].bGlow == bGlow) Order.Add(I);
	if (Order.Num() == 0)
	{
		Mesh->ClearMeshSection(Section);
		return;
	}
	if (!bGlow)
	{
		Order.Sort([this, &Cam](int32 A, int32 B) { return FVector::DistSquared(Parts[A].Pos, Cam) > FVector::DistSquared(Parts[B].Pos, Cam); });
	}
	TArray<FVector> V; TArray<int32> Idx; TArray<FVector> N; TArray<FVector2D> UV0, UV1, Empty; TArray<FLinearColor> C; TArray<FProcMeshTangent> Tan;
	V.Reserve(Order.Num() * 4); Idx.Reserve(Order.Num() * 6);
	for (int32 I : Order)
	{
		const FRSGParticle& P = Parts[I];
		const float T = P.Age / P.Life;
		float Size = FMath::Lerp(P.Size0, P.Size1, 1.f - (1.f - T) * (1.f - T));
		const FVector ToCam = Cam - P.Pos;
		const float Dist = ToCam.Size();
		float Alpha = P.Color.A;
		if (P.OnDeath && bGlow) {}
		else if (bGlow) Alpha *= P.Trail > 0.f ? FMath::Min(1.f, (1.f - T) * 5.f) : (1.f - T);
		else Alpha *= FMath::Min(1.f, T * 8.f) * (1.f - T) * FMath::Clamp((Dist - 100.f) / 400.f, 0.f, 1.f);
		if (bGlow) Size = FMath::Max(Size, Dist * 0.0025f);

		FVector Ax, Ay;
		if (P.Stretch > 0.f)
		{
			const FVector Dir = P.Vel.GetSafeNormal();
			const float Len = P.OnDeath ? FMath::Min(P.Stretch, (float)P.Vel.Size() * P.Age + 50.f) : P.Stretch;
			Ax = Dir * Len * 0.5f;
			Ay = FVector::CrossProduct(Dir, ToCam).GetSafeNormal() * Size * 0.5f;
		}
		else
		{
			const float Sn = FMath::Sin(P.Rot), Cs = FMath::Cos(P.Rot);
			Ax = (Right * Cs + Up * Sn) * Size * 0.5f;
			Ay = (Up * Cs - Right * Sn) * Size * 0.5f;
		}
		const FVector Ctr = (P.Stretch > 0.f && P.OnDeath) ? P.Pos - Ax : P.Pos;
		const int32 B = V.Num();
		V.Append({ Ctr - Ax - Ay, Ctr + Ax - Ay, Ctr + Ax + Ay, Ctr - Ax + Ay });
		UV0.Append({ FVector2D(0, 1), FVector2D(1, 1), FVector2D(1, 0), FVector2D(0, 0) });
		Idx.Append({ B, B + 1, B + 2, B, B + 2, B + 3 });
		for (int32 K = 0; K < 4; ++K)
		{
			UV1.Add(FVector2D(P.Shape, P.Gain));
			C.Add(WithA(P.Color, Alpha));
			N.Add(FVector::UpVector);
		}
	}
	Mesh->CreateMeshSection_LinearColor(Section, V, Idx, N, UV0, UV1, Empty, Empty, C, Tan, false);
}
