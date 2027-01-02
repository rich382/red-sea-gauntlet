#include "RSGDeckFight.h"
#include "RSGFx.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/InputComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "InputCoreTypes.h"
#include "Components/DirectionalLightComponent.h"
#include "RSGWaveTable.h"

namespace
{
	enum EPose { PAim, PCrouch, PRun0, PClimb = PRun0 + 6, PDown, PPerLook };
	const int32 GAim = PPerLook * 3, GReady = GAim + 1, GDown = GAim + 2, SBase = GAim + 3;
	const TCHAR* GunNames[3] = { TEXT("carbine"), TEXT("shotgun"), TEXT("pistol") };
	const FVector HipAt[3] = { FVector(24, 13, -19), FVector(22, 13, -17), FVector(36, 11, -14) };
	const FVector AdsAt[3] = { FVector(27, 0, -16.6), FVector(20, 0, -10.8), FVector(30, 0, -8.6) };
	const FVector MuzzleAt[3] = { FVector(62, 0, 7.8), FVector(67, 0, 8.2), FVector(16, 0, 6.2) };
	const TCHAR* SoundNames[] = { TEXT("shot0"), TEXT("shot1"), TEXT("shot2"), TEXT("eshot"), TEXT("rel0"), TEXT("rel1"), TEXT("dry"), TEXT("swap"), TEXT("hit"),
		TEXT("kill"), TEXT("hurt"), TEXT("impact"), TEXT("step"), TEXT("pick"), TEXT("warn"), TEXT("alarm"), TEXT("win"), TEXT("lose"), TEXT("sea") };
	const TCHAR* CrewNames[4] = { TEXT("Mate Reyes"), TEXT("Bosun Okafor"), TEXT("Eng. Santos"), TEXT("AB Novak") };
	const FLinearColor FeedGood(0.55f, 1.f, 0.65f), FeedBad(1.f, 0.45f, 0.35f), FeedInfo(0.9f, 0.9f, 0.85f);
}

bool ARSGDeckFight::AssetsAvailable()
{
	return LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Gfx/Mesh/SM_Deck_F.SM_Deck_F")) != nullptr;
}

const TCHAR* ARSGDeckFight::CrewName(int32 I) { return CrewNames[FMath::Clamp(I, 0, 3)]; }

ARSGDeckFight::ARSGDeckFight()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Cam = CreateDefaultSubobject<UCameraComponent>(TEXT("Cam"));
	Cam->SetupAttachment(RootComponent);
	Cam->SetFieldOfView(90.f);
	GunRoot = CreateDefaultSubobject<USceneComponent>(TEXT("GunRoot"));
	GunRoot->SetupAttachment(Cam);
	GunMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GunMesh"));
	GunMesh->SetupAttachment(GunRoot);
	ArmMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArmMesh"));
	ArmMesh->SetupAttachment(GunRoot);
	for (UStaticMeshComponent* C : { GunMesh.Get(), ArmMesh.Get() })
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetLightingChannels(true, true, false);
	}
	// Lift shadows so boarders stay readable between the containers.
	FPostProcessSettings& PP = Cam->PostProcessSettings;
	Cam->PostProcessBlendWeight = 1.f;
	PP.bOverride_AutoExposureBias = true; PP.AutoExposureBias = 0.55f;
	PP.bOverride_AutoExposureSpeedUp = true; PP.AutoExposureSpeedUp = 4.f;
	PP.bOverride_AutoExposureSpeedDown = true; PP.AutoExposureSpeedDown = 3.f;
	PP.bOverride_LocalExposureHighlightContrastScale = true; PP.LocalExposureHighlightContrastScale = 0.75f;
	PP.bOverride_LocalExposureShadowContrastScale = true; PP.LocalExposureShadowContrastScale = 0.6f;
	PP.bOverride_ColorContrast = true; PP.ColorContrast = FVector4(1.f, 1.f, 1.f, 1.0f);
	PP.bOverride_FilmToe = true; PP.FilmToe = 0.45f;
	AutoPossessAI = EAutoPossessAI::Disabled;
}

void ARSGDeckFight::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &ARSGDeckFight::OnTurn);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &ARSGDeckFight::OnLook);
}

UStaticMesh* ARSGDeckFight::LoadMesh(const FString& Name)
{
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Gfx/Mesh/%s_F.%s_F"), *Name, *Name));
	if (!M) { ++MissingAssets; UE_LOG(LogTemp, Error, TEXT("RSG-GFX missing %s"), *Name); }
	return M;
}

UStaticMeshComponent* ARSGDeckFight::MakeComp(UStaticMesh* Mesh, USceneComponent* Parent, bool bShadow)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Parent);
	C->SetMobility(EComponentMobility::Movable);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(bShadow);
	C->SetStaticMesh(Mesh);
	C->RegisterComponent();
	return C;
}

// Shadowless fill light. The sun is 10 lux.
UDirectionalLightComponent* ARSGDeckFight::MakeFill(float Lux, bool bCharactersOnly)
{
	UDirectionalLightComponent* L = NewObject<UDirectionalLightComponent>(this);
	L->SetupAttachment(RootComponent);
	L->SetMobility(EComponentMobility::Movable);
	L->SetAtmosphereSunLight(false);
	L->SetCastShadows(false);
	L->SetIntensity(Lux);
	L->SetLightColor(FLinearColor(0.92f, 0.96f, 1.f));
	L->SetSpecularScale(0.1f);
	L->SetIndirectLightingIntensity(0.f);
	L->SetVolumetricScatteringIntensity(0.f);
	L->SetForwardShadingPriority(0);
	if (bCharactersOnly) L->SetLightingChannels(false, true, false);
	L->RegisterComponent();
	return L;
}

void ARSGDeckFight::Begin(const Deck::Config& Cfg)
{
	MakeComp(LoadMesh(TEXT("SM_Deck")), RootComponent);
	{
		const FVector Away = -FVector(RSGSunDir[0], RSGSunDir[1], 0.0).GetSafeNormal();
		UDirectionalLightComponent* Fill = MakeFill(1.3f, false);
		Fill->SetWorldRotation((-(Away + FVector(0, 0, 0.6))).Rotation());
		CharFill = MakeFill(3.2f, true);
	}
	for (int32 I = 0; I < 3; ++I)
	{
		Guns.Add(LoadMesh(FString::Printf(TEXT("SM_W_%s"), GunNames[I])));
		Arms.Add(LoadMesh(FString::Printf(TEXT("SM_Arms_%s"), GunNames[I])));
	}
	for (const TCHAR* L : { TEXT("A"), TEXT("B"), TEXT("C") })
	{
		const FString B = FString::Printf(TEXT("SM_P%s_"), L);
		Poses.Add(LoadMesh(B + TEXT("Aim")));
		Poses.Add(LoadMesh(B + TEXT("Crouch")));
		for (int32 I = 0; I < 6; ++I) Poses.Add(LoadMesh(B + FString::Printf(TEXT("Run%d"), I)));
		Poses.Add(LoadMesh(B + TEXT("Climb")));
		Poses.Add(LoadMesh(B + TEXT("Down")));
	}
	for (const TCHAR* N : { TEXT("SM_G_Aim"), TEXT("SM_G_Ready"), TEXT("SM_G_Down"), TEXT("SM_SA_Cower"), TEXT("SM_SA_Wave"), TEXT("SM_SA_Down"), TEXT("SM_SB_Cower"), TEXT("SM_SB_Wave"), TEXT("SM_SB_Down") })
		Poses.Add(LoadMesh(N));
	UStaticMesh* Kit = LoadMesh(TEXT("SM_Medkit"));
	for (int32 I = 0; I < Deck::NumKits; ++I) Kits.Add(MakeComp(Kit, RootComponent));
	for (const TCHAR* N : SoundNames)
	{
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Gfx/Snd/S_%s.S_%s"), N, N)))
		{
			Sounds.Add(FName(N), S);
			++SoundsLoaded;
		}
	}
	if (TObjectPtr<USoundBase>* S = Sounds.Find(FName(TEXT("sea")))) Ambience = UGameplayStatics::SpawnSound2D(this, S->Get(), 0.5f);

	bRunning = true;
	Restart(Cfg);
}

void ARSGDeckFight::Restart(const Deck::Config& Cfg)
{
	Sim = Deck::Sim();
	Sim.Init(Cfg);
	for (int32 I = 0; I < Bodies.Num(); ++I) { Bodies[I]->SetStaticMesh(nullptr); Shown[I] = -1; }
	FeedLines.Reset();
	BannerTime = 0.f;
	LastImpactSound = 0.f;
	LookX = LookY = Wall = 0.f;
	bTriggerArmed = false;
	SyncView(0.f);
	SyncActors(0.f);
}

void ARSGDeckFight::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Ambience) Ambience->Stop();
	Super::EndPlay(Reason);
}

void ARSGDeckFight::Say(const FString& Text, float Seconds) { Banner = Text; BannerTime = Seconds; }

void ARSGDeckFight::Feed(const FString& Text, const FLinearColor& Color)
{
	FeedLines.Add({ Text, Color, 4.f });
	if (FeedLines.Num() > 5) FeedLines.RemoveAt(0);
}

void ARSGDeckFight::Sound(const TCHAR* Name, float Volume, float Pitch)
{
	if (TObjectPtr<USoundBase>* S = Sounds.Find(FName(Name))) UGameplayStatics::PlaySound2D(this, S->Get(), Volume, Pitch);
}

void ARSGDeckFight::SoundAt(const TCHAR* Name, const Deck::V3& At, float Volume)
{
	const float D = (At - Sim.Pos).Len();
	const float V = Volume * FMath::Clamp(1.f - D / 6000.f, 0.12f, 1.f);
	Sound(Name, V, FMath::FRandRange(0.92f, 1.08f));
}

void ARSGDeckFight::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bRunning) return;
	BannerTime -= Dt;
	for (int32 I = FeedLines.Num() - 1; I >= 0; --I) { FeedLines[I].Time -= Dt; if (FeedLines[I].Time <= 0.f) FeedLines.RemoveAt(I); }

	Deck::Input In;
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (bAutoPilot) In = Sim.Bot(Dt, AutoSkill);
	else if (PC && !bFrozen)
	{
		auto Down = [PC](const FKey& K) { return PC->IsInputKeyDown(K); };
		auto Hit = [PC](const FKey& K) { return PC->WasInputKeyJustPressed(K); };
		In.Fwd = (Down(EKeys::W) ? 1.f : 0.f) - (Down(EKeys::S) ? 1.f : 0.f);
		In.Right = (Down(EKeys::D) ? 1.f : 0.f) - (Down(EKeys::A) ? 1.f : 0.f);
		if (Hit(EKeys::RightBracket)) { Sensitivity = FMath::Min(5.f, Sensitivity * 1.15f); Feed(FString::Printf(TEXT("Mouse sensitivity %.2f"), Sensitivity), FeedInfo); }
		if (Hit(EKeys::LeftBracket)) { Sensitivity = FMath::Max(0.3f, Sensitivity / 1.15f); Feed(FString::Printf(TEXT("Mouse sensitivity %.2f"), Sensitivity), FeedInfo); }
		const float Sens = Sensitivity * FMath::Lerp(1.f, 0.85f, Sim.Ads);
		In.DYaw = LookX * Sens + ((Down(EKeys::Right) ? 1.f : 0.f) - (Down(EKeys::Left) ? 1.f : 0.f)) * 120.f * Dt;
		In.DPitch = LookY * Sens + ((Down(EKeys::Up) ? 1.f : 0.f) - (Down(EKeys::Down) ? 1.f : 0.f)) * 80.f * Dt;
		// the trigger may still be held from the ship turret
		if (!Down(EKeys::LeftMouseButton)) bTriggerArmed = true;
		In.Fire = bTriggerArmed && Down(EKeys::LeftMouseButton);
		In.FirePressed = bTriggerArmed && Hit(EKeys::LeftMouseButton);
		In.Ads = Down(EKeys::RightMouseButton);
		In.Reload = Hit(EKeys::R);
		In.Jump = Hit(EKeys::SpaceBar);
		In.Sprint = Down(EKeys::LeftShift);
		In.Crouch = Down(EKeys::LeftControl) || Down(EKeys::C);
		In.Use = Down(EKeys::E);
		if (Hit(EKeys::One)) In.Select = 0;
		if (Hit(EKeys::Two)) In.Select = 1;
		if (Hit(EKeys::Three)) In.Select = 2;
		if (Hit(EKeys::MouseScrollDown) || Hit(EKeys::Q)) In.Cycle = 1;
		if (Hit(EKeys::MouseScrollUp)) In.Cycle = -1;
	}
	SwayX = FMath::FInterpTo(SwayX, FMath::Clamp(In.DYaw, -4.f, 4.f), Dt, 10.f);
	SwayY = FMath::FInterpTo(SwayY, FMath::Clamp(In.DPitch, -4.f, 4.f), Dt, 10.f);
	LookX = LookY = 0.f;
	if (!bFrozen)
	{
		Sim.Tick(In, Dt);
		for (int32 Extra = 1; bAutoPilot && Extra < (int32)SimSpeed && !Sim.Result; ++Extra)
		{
			HandleEvents();
			Sim.Tick(Sim.Bot(Dt, AutoSkill), Dt);
		}
	}
	SyncView(Dt);
	HandleEvents();
	SyncActors(Dt);
}

void ARSGDeckFight::SyncView(float Dt)
{
	const float Roll = Sim.Result == 2 ? FMath::Min(1.f, Sim.EndT * 1.5f) * 25.f : 0.f;
	const Deck::V3 E = Sim.Eye();
	Cam->SetRelativeLocationAndRotation(FVector(E.X, E.Y, E.Z), FRotator(Sim.Pitch + Sim.KickP, Sim.Yaw + Sim.KickY, Roll));
	const Deck::WeaponDef& W = Deck::WDef(Sim.Cur);
	const float A = Sim.Ads * Sim.Ads * (3.f - 2.f * Sim.Ads);
	Fov = 90.f * FMath::Lerp(1.f, W.Zoom, A) + Sim.Sprint * 5.f;
	Cam->SetFieldOfView(Fov);

	if (ShownGun != Sim.Cur)
	{
		ShownGun = Sim.Cur;
		GunMesh->SetStaticMesh(Guns[Sim.Cur]);
		ArmMesh->SetStaticMesh(Arms[Sim.Cur]);
	}
	GunRoot->SetVisibility(Sim.Result != 2, true);

	const float Free = 1.f - A * 0.85f;
	const float Move = FMath::Clamp(Sim.Vel.Len2() / 430.f, 0.f, 1.4f) * (Sim.Ground ? 1.f : 0.2f);
	FVector L = FMath::Lerp(HipAt[Sim.Cur], AdsAt[Sim.Cur], (double)A);
	FRotator R = FRotator::ZeroRotator;
	L += FVector(0, FMath::Sin(Sim.Bob) * 0.9f * Move, -FMath::Abs(FMath::Cos(Sim.Bob)) * 0.9f * Move + FMath::Sin(Sim.Time * 1.6f) * 0.15f) * Free;
	L += FVector(0, -SwayX * 0.5f, -SwayY * 0.4f - Sim.Land * 2.f) * Free;
	R.Yaw -= SwayX * 0.8f * Free;
	// recoil
	const float K = Sim.Kick * (Sim.Cur == 0 ? 1.f : 1.8f);
	L.X -= K * (2.6f - A);
	R.Pitch += K * (1.6f - A * 0.8f);
	// sprint
	L += FVector(-3, -3, -3) * Sim.Sprint;
	R.Yaw -= 32.f * Sim.Sprint; R.Pitch -= 8.f * Sim.Sprint; R.Roll -= 10.f * Sim.Sprint;
	// reload
	if (Sim.ReloadT > 0.f)
	{
		const float T = 1.f - Sim.ReloadT / Sim.ReloadTime(Sim.Cur);
		const float B = FMath::Sin(FMath::Clamp(T, 0.f, 1.f) * PI);
		const float Hold = FMath::Min(1.f, B * 1.8f);
		L += FVector(0, -2, -5) * Hold + FVector(0, 0, FMath::Sin(T * 18.f) * 0.6f * Hold);
		R.Roll -= 28.f * Hold; R.Pitch += 12.f * Hold; R.Yaw -= 10.f * Hold;
	}
	if (Sim.SwapT > 0.f)
	{
		const float T = 1.f - Sim.SwapT / Deck::WDef(Sim.Next >= 0 ? Sim.Next : Sim.Cur).Swap;
		const float B = FMath::Sin(FMath::Clamp(T, 0.f, 1.f) * PI);
		L.Z -= 22.f * B; R.Pitch -= 35.f * B;
	}
	// pull back near walls
	const float Ahead = Sim.Trace(E, Sim.Aim(), 110.f);
	Wall = FMath::FInterpTo(Wall, FMath::Clamp((110.f - Ahead) / 70.f, 0.f, 1.f), Dt, 12.f);
	L += FVector(-12, 0, -6) * Wall; R.Pitch += 30.f * Wall;
	GunRoot->SetRelativeLocationAndRotation(L, R);
	// key light from over the player's shoulder, characters and weapon only
	if (CharFill) CharFill->SetWorldRotation(FRotator(-28.f, Sim.Yaw + 30.f, 0.f));
}

void ARSGDeckFight::HandleEvents()
{
	ARSGFx* Fx = ARSGFx::Get(GetWorld());
	for (const Deck::Event& E : Sim.Events)
	{
		switch (E.Type)
		{
		case Deck::EvShot:
		{
			const FVector M = GunRoot->GetComponentTransform().TransformPosition(MuzzleAt[E.I]);
			if (E.F > 0.f) { if (Fx) Fx->GunShot(M, ToWorld(E.B), 0.2f, true, true); break; }
			if (Fx) Fx->GunShot(M, ToWorld(E.B), E.I == 1 ? 1.3f : 0.8f, Sim.Shots % 2 == 0 || E.I != 0, true);
			Sound(E.I == 0 ? TEXT("shot0") : (E.I == 1 ? TEXT("shot1") : TEXT("shot2")), 0.7f, FMath::FRandRange(0.95f, 1.05f));
			break;
		}
		case Deck::EvImpact:
		{
			const bool bWater = E.B.Z > 1.5f;
			if (Fx) Fx->BulletHit(ToWorld(E.A), FVector(E.B.X, E.B.Y, E.B.Z).GetSafeNormal(), bWater ? 2 : 0);
			if (!bWater && Sim.Time - LastImpactSound > 0.08f && (E.A - Sim.Pos).Len() < 1500.f) { LastImpactSound = Sim.Time; SoundAt(TEXT("impact"), E.A, 0.6f); }
			break;
		}
		case Deck::EvFlesh:
			if (Fx) Fx->BulletHit(ToWorld(E.A), FVector(E.B.X, E.B.Y, E.B.Z), 1);
			if (Sim.Time - LastImpactSound > 0.05f) { LastImpactSound = Sim.Time; Sound(TEXT("hit"), 0.8f, Sim.HitHead ? 1.4f : 1.f); }
			break;
		case Deck::EvEnemyShot:
		case Deck::EvGuardShot:
		{
			const bool bAtMe = E.Type == Deck::EvEnemyShot && E.I < 0 && E.F > 0.f;
			if (Fx) Fx->GunShot(ToWorld(E.A), ToWorld(E.B), 1.4f, !bAtMe || FMath::RandBool(), false);
			if (Fx && E.F > 0.f && E.I >= 0) Fx->BulletHit(ToWorld(E.B), (ToWorld(E.A) - ToWorld(E.B)).GetSafeNormal(), 1);
			SoundAt(TEXT("eshot"), E.A, 0.8f);
			break;
		}
		case Deck::EvKill:
			if (FMath::Fmod(E.F, 2.f) > 0.5f)
			{
				Sound(TEXT("kill"), 0.8f);
				Feed(E.F >= 2.f ? TEXT("Boarder down  -  headshot") : TEXT("Boarder down"), FeedGood);
			}
			else Feed(TEXT("Security dropped a boarder"), FeedInfo);
			break;
		case Deck::EvHurt: Sound(TEXT("hurt"), 0.8f, FMath::FRandRange(0.9f, 1.1f)); break;
		case Deck::EvReload: Sound(TEXT("rel0")); break;
		case Deck::EvReloadEnd: Sound(TEXT("rel1")); break;
		case Deck::EvSwap: Sound(TEXT("swap")); break;
		case Deck::EvDry: Sound(TEXT("dry")); break;
		case Deck::EvStep: Sound(TEXT("step"), E.F, FMath::FRandRange(0.85f, 1.15f)); break;
		case Deck::EvLand: Sound(TEXT("step"), 1.f, 0.7f); break;
		case Deck::EvBoard:
			Feed(FString::Printf(TEXT("Boarder climbing the %s rail"), E.A.Y > 0 ? TEXT("starboard") : TEXT("port")), FeedBad);
			break;
		case Deck::EvCrewHit: Sound(TEXT("warn"), 0.7f); Feed(FString::Printf(TEXT("%s is under fire!"), CrewName(E.I)), FeedBad); break;
		case Deck::EvCrewDown: Sound(TEXT("warn")); Say(FString::Printf(TEXT("%s IS DOWN - REACH THEM AND HOLD E"), *FString(CrewName(E.I)).ToUpper()), 3.5f); break;
		case Deck::EvCrewLost: Feed(FString::Printf(TEXT("%s was lost"), CrewName(E.I)), FeedBad); break;
		case Deck::EvRevived: Sound(TEXT("pick")); Feed(FString::Printf(TEXT("%s is back up"), CrewName(E.I)), FeedGood); break;
		case Deck::EvGuardDown: Feed(TEXT("Security contractor down"), FeedBad); break;
		case Deck::EvPickup: Sound(TEXT("pick")); Feed(TEXT("Supply kit: health, armor and ammo restored"), FeedGood); break;
		case Deck::EvWave:
			if (E.I == 1) { Sound(TEXT("alarm"), 0.5f); Say(TEXT("PIRATES BOARDING - PROTECT YOUR CREW"), 4.f); }
			else { Sound(TEXT("alarm"), 0.6f); Say(FString::Printf(TEXT("BOARDING WAVE %d OF %d"), E.I, Sim.Waves), 3.f); }
			break;
		case Deck::EvEnd:
			Sound(E.I == 1 ? TEXT("win") : TEXT("lose"));
			Say(E.I == 1 ? TEXT("DECK SECURED") : (E.I == 2 ? TEXT("YOU HAVE FALLEN") : TEXT("THE CREW IS LOST")), 5.f);
			break;
		default: break;
		}
	}
	Sim.Events.clear();
}

void ARSGDeckFight::SyncActors(float Dt)
{
	while (Bodies.Num() < (int32)Sim.Actors.size())
	{
		Bodies.Add(MakeComp(nullptr, RootComponent));
		Bodies.Last()->SetLightingChannels(true, true, false);
		Shown.Add(-1);
	}
	for (int32 I = 0; I < (int32)Sim.Actors.size(); ++I)
	{
		const Deck::Actor& A = Sim.Actors[I];
		UStaticMeshComponent* C = Bodies[I];
		int32 Stand, Down;
		if (A.K == Deck::Pirate)
		{
			const int32 B = A.Look * PPerLook;
			Down = B + PDown;
			if (A.S == Deck::Climbing) Stand = B + (A.T < 2.f ? (int32)PClimb : (int32)PRun0 + 1);
			else if (A.Moving_) Stand = B + PRun0 + ((int32)(A.Anim * 6.f)) % 6;
			else Stand = B + (A.Crouch ? PCrouch : PAim);
		}
		else if (A.K == Deck::Guard) { Stand = A.S == Deck::Fighting ? GAim : GReady; Down = GDown; }
		else
		{
			const int32 B = SBase + A.Look * 3;
			Stand = (Sim.Result == 1 || Sim.Time < 2.5f) ? B + 1 : B;
			Down = B + 2;
		}
		int32 Pose = Stand;
		FVector L(A.Pos.X, A.Pos.Y, A.Pos.Z);
		FRotator R(0, A.Yaw, 0);
		const FVector Fwd = R.Vector();
		if (!A.Alive())
		{
			const float T = FMath::Clamp(A.Fall / 0.4f, 0.f, 1.f);
			if (T < 1.f) { R.Pitch = 80.f * T * T; L.Z += 10.f * T; }
			else { Pose = Down; L -= Fwd * 90.f; }
		}
		else
		{
			R.Pitch = A.Flinch * 7.f + A.Recoil * 1.5f;
			if (A.K == Deck::Sailor) { R.Roll = FMath::Sin(A.Anim * 5.f) * 1.5f; R.Pitch += FMath::Sin(A.Anim * 3.f) * 2.f; }
			if (A.S == Deck::Climbing) R.Roll = FMath::Sin(A.T * 9.f) * 5.f;
			if (A.Moving_) R.Roll = FMath::Sin(A.Anim * 2.f * PI) * 2.f;
		}
		if (Shown[I] != Pose)
		{
			Shown[I] = Pose;
			C->SetStaticMesh(Poses[Pose]);
			C->SetRelativeScale3D(FVector(A.Heavy ? 1.1f : 1.f));
		}
		C->SetRelativeLocationAndRotation(L, R);
	}
	for (int32 I = 0; I < Kits.Num(); ++I)
	{
		Kits[I]->SetVisibility(Sim.KitCool[I] <= 0.f);
		Kits[I]->SetRelativeLocationAndRotation(FVector(Deck::KitAt[I][0], Deck::KitAt[I][1], 45.f + FMath::Sin(Sim.Time * 2.5f + I) * 8.f), FRotator(0, Sim.Time * 70.f, 0));
		Kits[I]->SetRelativeScale3D(FVector(1.4f));
	}
}
