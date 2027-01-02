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
#include "RSGFx.h"
#include "RSGWaveTable.h"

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
		const FVector ToSun(RSGSunDir[0], RSGSunDir[1], RSGSunDir[2]);
		if (Sun->GetRootComponent()) Sun->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		Sun->SetActorRotation((-ToSun).Rotation());
		if (UDirectionalLightComponent* Light = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetIntensity(10.f);
			Light->SetLightSourceAngle(0.8f);
			Light->SetLightColor(FLinearColor(1.f, 0.97f, 0.93f));
			Light->SetAtmosphereSunLight(true);
			Light->SetCastShadows(true);
			Light->SetUseTemperature(true);
			Light->SetTemperature(5800.f);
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
				Comp->SetIntensity(1.6f);
				Comp->SetRealTimeCaptureEnabled(true);
				Comp->RecaptureSky();
			}
		}
	}

	{
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsOfClass(World, AExponentialHeightFog::StaticClass(), Found);
		AExponentialHeightFog* Fog = Found.Num() > 0 ? Cast<AExponentialHeightFog>(Found[0])
			: World->SpawnActor<AExponentialHeightFog>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (Fog)
		{
			if (UExponentialHeightFogComponent* Comp = Fog->GetComponent())
			{
				Comp->SetFogDensity(0.004f);
				Comp->SetFogHeightFalloff(0.08f);
				Comp->SetStartDistance(15000.f);
				Comp->SetFogMaxOpacity(0.85f);
				// Sky atmosphere supplies the fog colour; keep a faint warm dust tint.
				Comp->SetFogInscatteringColor(FLinearColor(0.03f, 0.03f, 0.03f));
				Comp->SetVolumetricFog(false);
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
			PP->Settings.AutoExposureBias = 0.2f;
			PP->Settings.bOverride_AutoExposureMinBrightness = true;
			PP->Settings.AutoExposureMinBrightness = -1.f;
			PP->Settings.bOverride_AutoExposureMaxBrightness = true;
			PP->Settings.AutoExposureMaxBrightness = 12.f;
			PP->Settings.bOverride_AutoExposureSpeedUp = true;
			PP->Settings.AutoExposureSpeedUp = 2.5f;
			PP->Settings.bOverride_AutoExposureSpeedDown = true;
			PP->Settings.AutoExposureSpeedDown = 1.5f;
			PP->Settings.bOverride_BloomIntensity = true;
			PP->Settings.BloomIntensity = 0.45f;
			PP->Settings.bOverride_BloomThreshold = true;
			PP->Settings.BloomThreshold = -1.f;
			PP->Settings.bOverride_MotionBlurAmount = true;
			PP->Settings.MotionBlurAmount = 0.f;
			PP->Settings.bOverride_VignetteIntensity = true;
			PP->Settings.VignetteIntensity = 0.22f;
			PP->Settings.bOverride_ColorSaturation = true;
			PP->Settings.ColorSaturation = FVector4(1.f, 1.f, 1.f, 1.04f);
			PP->Settings.bOverride_ColorContrast = true;
			PP->Settings.ColorContrast = FVector4(1.f, 1.f, 1.f, 1.08f);
			PP->Settings.bOverride_WhiteTemp = true;
			PP->Settings.WhiteTemp = 6500.f;
			PP->Settings.bOverride_FilmSlope = true;
			PP->Settings.FilmSlope = 0.88f;
			PP->Settings.bOverride_FilmToe = true;
			PP->Settings.FilmToe = 0.52f;
			PP->Settings.bOverride_FilmShoulder = true;
			PP->Settings.FilmShoulder = 0.26f;
			PP->Settings.bOverride_LocalExposureHighlightContrastScale = true;
			PP->Settings.LocalExposureHighlightContrastScale = 0.8f;
			PP->Settings.bOverride_LocalExposureShadowContrastScale = true;
			PP->Settings.LocalExposureShadowContrastScale = 0.75f;
		}
	}

	ARSGFx::Get(World);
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
