#include "KC/KCDayNight.h"

#include "KC/KCCityTuning.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "EngineUtils.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"

AKCDayNight::AKCDayNight()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(RootComponent);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetAtmosphereSunLight(true);
	Moon->SetAtmosphereSunLightIndex(1);	// the sky draws it as a second disc
	Moon->bEnableLightShaftOcclusion = true;
	Moon->SetVolumetricScatteringIntensity(2.f);
	Exposure = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Exposure"));
	Exposure->SetupAttachment(RootComponent);
	Exposure->bUnbound = true;
}

float AKCDayNight::SunPitch(float Hour)
{
	return -(Hour - 6.f) * 15.f;
}

float AKCDayNight::Daylight(float Hour)
{
	// Sun height (sine of its elevation), eased so dusk and dawn last about an hour.
	const float Elevation = FMath::Sin((Hour - 6.f) / 12.f * UE_PI);
	return FMath::SmoothStep(-0.05f, 0.25f, Elevation);
}

void AKCDayNight::FindScene()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (!Sun)
	{
		TActorIterator<ADirectionalLight> It(World);
		Sun = It ? *It : nullptr;
	}
	if (!Fog)
	{
		TActorIterator<AExponentialHeightFog> It(World);
		Fog = It ? *It : nullptr;
	}
	if (!Sky)
	{
		TActorIterator<ASkyLight> It(World);
		Sky = It ? *It : nullptr;
	}
}

void AKCDayNight::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	FindScene();
}

void AKCDayNight::BeginPlay()
{
	Super::BeginPlay();
	if (Tuning)
	{
		Tuning->ApplyTo(this);
	}
	FindScene();
	if (Sun)
	{
		UDirectionalLightComponent* Light = Cast<UDirectionalLightComponent>(Sun->GetLightComponent());
		Sun->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		if (Light)
		{
			Light->bEnableLightShaftOcclusion = true;
			Light->bEnableLightShaftBloom = true;
			Light->SetVolumetricScatteringIntensity(1.5f);
			Light->MarkRenderStateDirty();
		}
	}
	if (Fog)
	{
		UExponentialHeightFogComponent* F = Fog->GetComponent();
		F->SetVolumetricFog(true);
		F->SetVolumetricFogExtinctionScale(VolumetricExtinction);
		F->SetVolumetricFogScatteringDistribution(0.6f);	// forward scattering: shafts toward the light
	}
	if (Sky)
	{
		USkyLightComponent* S = Sky->GetLightComponent();
		S->SetMobility(EComponentMobility::Movable);
		S->bRealTimeCapture = true;	// ambient follows the sky as it changes
		S->MarkRenderStateDirty();
	}
	Apply();
}

void AKCDayNight::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (DayLengthMinutes > 0.f)
	{
		Hour = FMath::Fmod(Hour + DeltaTime * 24.f / (DayLengthMinutes * 60.f), 24.f);
		Apply();
	}
}

FLinearColor AKCDayNight::FogInscattering(float Daylight, const FLinearColor& DayColor, const FLinearColor& GlowColor, float GlowLuminance)
{
	return FMath::Lerp(GlowColor * GlowLuminance, DayColor, FMath::Clamp(Daylight, 0.f, 1.f));
}

void AKCDayNight::Apply()
{
	const float Day = Daylight(Hour);
	const float Pitch = SunPitch(Hour);
	if (Sun)
	{
		Sun->SetActorRotation(FRotator(Pitch, SunYaw, 0.f));
		Sun->GetLightComponent()->SetIntensity(SunIntensity * Day);
	}
	// The moon runs opposite the sun.
	Moon->SetWorldRotation(FRotator(Pitch + 180.f, SunYaw, 0.f));
	Moon->SetIntensity(MoonIntensity * (1.f - Day));
	Moon->SetLightColor(MoonColor);
	if (Fog)
	{
		Fog->GetComponent()->SetFogDensity(FMath::Lerp(FogDensityNight, FogDensityDay, Day));
		Fog->GetComponent()->SetFogInscatteringColor(FogInscattering(Day, FogColorDay, CityGlowColor, CityGlowLuminance));
	}
	if (Sky)
	{
		Sky->GetLightComponent()->SetIntensity(FMath::Lerp(SkyIntensityNight, 1.f, Day));
	}
	if (CityParameters)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, CityParameters, TEXT("Night"), 1.f - Day);
	}
	FPostProcessSettings& Settings = Exposure->Settings;
	Settings.bOverride_AutoExposureMinBrightness = Settings.bOverride_AutoExposureMaxBrightness = true;
	Settings.AutoExposureMinBrightness = MinExposureEV100;
	Settings.AutoExposureMaxBrightness = MaxExposureEV100;
}
