#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "RSGDeckSim.h"
#include "RSGDeckFight.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UCameraComponent;
class USceneComponent;
class USoundBase;
class UAudioComponent;
class UDirectionalLightComponent;

struct FRSGFeedLine { FString Text; FLinearColor Color; float Time; };

UCLASS()
class REDSEAGAUNTLET_API ARSGDeckFight : public APawn
{
	GENERATED_BODY()

public:
	ARSGDeckFight();
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void Begin(const Deck::Config& Cfg);
	FVector ToWorld(const Deck::V3& P) const { return GetActorLocation() + FVector(P.X, P.Y, P.Z); }
	void Say(const FString& Text, float Seconds = 3.f);
	void Feed(const FString& Text, const FLinearColor& Color);
	static const TCHAR* CrewName(int32 I);
	void Sound(const TCHAR* Name, float Volume = 1.f, float Pitch = 1.f);

	Deck::Sim Sim;
	TArray<FRSGFeedLine> FeedLines;
	FString Banner;
	float BannerTime = 0.f;
	float Sensitivity = 1.0f;
	float SimSpeed = 1.f;
	bool bDrill = false;
	int32 Bonus = 0;
	float ViewFov() const { return Fov; }
	static bool AssetsAvailable();
	void Restart(const Deck::Config& Cfg);
	void Refresh() { SyncView(0.f); HandleEvents(); SyncActors(0.f); }
	bool bRunning = false;
	bool bAutoPilot = false;
	bool bFrozen = false;
	float AutoSkill = 1.f;
	int32 MissingAssets = 0;
	int32 SoundsLoaded = 0;

private:
	void OnTurn(float V) { LookX += V; }
	void OnLook(float V) { LookY -= V; }
	UStaticMesh* LoadMesh(const FString& Name);
	UStaticMeshComponent* MakeComp(UStaticMesh* Mesh, USceneComponent* Parent, bool bShadow = true);
	void HandleEvents();
	void SyncActors(float Dt);
	void SyncView(float Dt);
	UDirectionalLightComponent* MakeFill(float Lux, bool bCharactersOnly);
	void SoundAt(const TCHAR* Name, const Deck::V3& At, float Volume = 1.f);

	UPROPERTY() TObjectPtr<UCameraComponent> Cam;
	UPROPERTY() TObjectPtr<USceneComponent> GunRoot;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> GunMesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> ArmMesh;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Guns;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Arms;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Poses;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Bodies;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Kits;
	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Sounds;
	UPROPERTY() TObjectPtr<UAudioComponent> Ambience;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> CharFill;

	TArray<int32> Shown;
	int32 ShownGun = -1;
	float LookX = 0.f, LookY = 0.f, SwayX = 0.f, SwayY = 0.f, Fov = 90.f, Wall = 0.f;
	float LastImpactSound = 0.f;
	bool bTriggerArmed = false;
};
