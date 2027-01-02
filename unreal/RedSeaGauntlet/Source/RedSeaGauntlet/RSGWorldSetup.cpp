#include "RSGWorldSetup.h"
#include "RSGOceanActor.h"
#include "Engine/World.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMeshActor.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "WaterBodyOceanActor.h"
#include "WaterZoneActor.h"

static bool HasActorOfClass(UWorld* World, UClass* Class)
{
	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsOfClass(World, Class, Found);
	return Found.Num() > 0;
}

ARSGOceanActor* URSGWorldSetup::EnsureMaritimeWorld(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (!HasActorOfClass(World, ASkyAtmosphere::StaticClass()))
	{
		World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}
	if (!HasActorOfClass(World, AVolumetricCloud::StaticClass()))
	{
		World->SpawnActor<AVolumetricCloud>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

	ADirectionalLight* Sun = nullptr;
	{
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsOfClass(World, ADirectionalLight::StaticClass(), Found);
		if (Found.Num() > 0)
		{
			Sun = Cast<ADirectionalLight>(Found[0]);
		}
		else
		{
			Sun = World->SpawnActor<ADirectionalLight>(FVector(0.f, 0.f, 4000.f), FRotator(-48.f, 40.f, 0.f), Params);
		}
	}
	if (Sun)
	{
		Sun->SetActorRotation(FRotator(-46.f, 38.f, 0.f));
		if (UDirectionalLightComponent* Light = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetIntensity(10.f);
			Light->SetLightColor(FLinearColor(1.f, 0.96f, 0.88f));
			Light->SetAtmosphereSunLight(true);
			Light->SetCastShadows(true);
			Light->SetUseTemperature(true);
			Light->SetTemperature(5600.f);
			Light->SetDynamicShadowDistanceMovableLight(80000.f);
		}
	}

	{
		ASkyLight* Sky = nullptr;
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsOfClass(World, ASkyLight::StaticClass(), Found);
		if (Found.Num() > 0)
		{
			Sky = Cast<ASkyLight>(Found[0]);
		}
		else
		{
			Sky = World->SpawnActor<ASkyLight>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		}
		if (Sky)
		{
			if (USkyLightComponent* Comp = Sky->GetLightComponent())
			{
				Comp->SetMobility(EComponentMobility::Movable);
				Comp->SetIntensity(1.15f);
				Comp->SetRealTimeCaptureEnabled(true);
				Comp->RecaptureSky();
			}
		}
	}

	if (!HasActorOfClass(World, AExponentialHeightFog::StaticClass()))
	{
		if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
		{
			if (UExponentialHeightFogComponent* Comp = Fog->GetComponent())
			{
				Comp->SetFogDensity(0.012f);
				Comp->SetFogHeightFalloff(0.12f);
				Comp->SetFogInscatteringColor(FLinearColor(0.35f, 0.55f, 0.72f));
				Comp->SetVolumetricFog(true);
				Comp->SetVolumetricFogExtinctionScale(0.6f);
			}
		}
	}

	{
		APostProcessVolume* PP = nullptr;
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsOfClass(World, APostProcessVolume::StaticClass(), Found);
		if (Found.Num() > 0)
		{
			PP = Cast<APostProcessVolume>(Found[0]);
		}
		else
		{
			PP = World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		}
		if (PP)
		{
			PP->bUnbound = true;
			PP->BlendWeight = 1.f;
			PP->Settings.bOverride_AutoExposureMethod = true;
			PP->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
			PP->Settings.bOverride_AutoExposureBias = true;
			PP->Settings.AutoExposureBias = 0.35f;
			PP->Settings.bOverride_AutoExposureMinBrightness = true;
			PP->Settings.AutoExposureMinBrightness = -2.f;
			PP->Settings.bOverride_AutoExposureMaxBrightness = true;
			PP->Settings.AutoExposureMaxBrightness = 16.f;
			PP->Settings.bOverride_AutoExposureSpeedUp = true;
			PP->Settings.AutoExposureSpeedUp = 8.f;
			PP->Settings.bOverride_AutoExposureSpeedDown = true;
			PP->Settings.AutoExposureSpeedDown = 8.f;
			PP->Settings.bOverride_BloomIntensity = true;
			PP->Settings.BloomIntensity = 0.28f;
			PP->Settings.bOverride_BloomThreshold = true;
			PP->Settings.BloomThreshold = 1.1f;
			PP->Settings.bOverride_MotionBlurAmount = true;
			PP->Settings.MotionBlurAmount = 0.f;
			PP->Settings.bOverride_VignetteIntensity = true;
			PP->Settings.VignetteIntensity = 0.22f;
			PP->Settings.bOverride_ColorSaturation = true;
			PP->Settings.ColorSaturation = FVector4(1.05f, 1.08f, 1.12f, 1.f);
			PP->Settings.bOverride_ColorContrast = true;
			PP->Settings.ColorContrast = FVector4(1.06f, 1.06f, 1.08f, 1.f);
			PP->Settings.bOverride_WhiteTemp = true;
			PP->Settings.WhiteTemp = 6200.f;
			PP->Settings.bOverride_FilmSlope = true;
			PP->Settings.FilmSlope = 0.88f;
			PP->Settings.bOverride_FilmToe = true;
			PP->Settings.FilmToe = 0.52f;
			PP->Settings.bOverride_FilmShoulder = true;
			PP->Settings.FilmShoulder = 0.26f;
		}
	}

	AWaterZone* Zone = nullptr;
	{
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsOfClass(World, AWaterZone::StaticClass(), Found);
		if (Found.Num() > 0)
		{
			Zone = Cast<AWaterZone>(Found[0]);
		}
		else
		{
			Zone = World->SpawnActor<AWaterZone>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		}
		if (Zone)
		{
			Zone->SetZoneExtent(FVector2D(1200000.f, 1200000.f));
		}
	}
	if (!HasActorOfClass(World, AWaterBodyOcean::StaticClass()))
	{
		World->SpawnActor<AWaterBodyOcean>(FVector(0.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
	}
	{
		TArray<AActor*> WaterBodies;
		UGameplayStatics::GetAllActorsOfClass(World, AWaterBodyOcean::StaticClass(), WaterBodies);
		for (AActor* Body : WaterBodies)
		{
			if (Body)
			{
				// Default WaterBodyOcean renders as a bounded volume in this runtime map.
				// Keep the actor for plugin/setup, and draw the Gerstner ocean instead.
				Body->SetActorHiddenInGame(true);
				Body->SetActorEnableCollision(false);
			}
		}
	}

	TArray<AActor*> Oceans;
	UGameplayStatics::GetAllActorsOfClass(World, ARSGOceanActor::StaticClass(), Oceans);
	if (Oceans.Num() > 0)
	{
		return Cast<ARSGOceanActor>(Oceans[0]);
	}
	return World->SpawnActor<ARSGOceanActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
}
