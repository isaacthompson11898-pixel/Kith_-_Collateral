#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KCDayNight.generated.h"

class ADirectionalLight;
class AExponentialHeightFog;
class ASkyLight;
class UDirectionalLightComponent;
class UKCCityTuning;
class UPostProcessComponent;
class UMaterialParameterCollection;

/**
 * Day-night cycle for the city: turns the level's sun through the day, brings a moon up opposite it, thickens the
 * volumetric fog at night (so neon and lamps glow through it) and keeps the sky light capturing in real time.
 * Uses the level's DirectionalLight, ExponentialHeightFog and SkyLight (the first of each found when left empty).
 */
UCLASS()
class KITHCOLLATERAL_API AKCDayNight : public AActor
{
	GENERATED_BODY()

public:
	/** The city's numbers (studio DA_Tuning rule): at BeginPlay its fields overwrite this actor's same-named settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning")
	TObjectPtr<UKCCityTuning> Tuning;

	AKCDayNight();

	/** Sun pitch at Hour (0-24): 0 at 6:00 rising, -90 overhead at noon, +90 straight under the city at midnight. Pure so it can be tested. */
	static float SunPitch(float Hour);

	/** Fog glow for the time of day: DayColor by day, the city's light pollution (GlowColor * GlowLuminance) at night. Pure so it can be tested. */
	static FLinearColor FogInscattering(float Daylight, const FLinearColor& DayColor, const FLinearColor& GlowColor, float GlowLuminance);

	/** 0 at night, easing to 1 in full day (dusk and dawn in between). Pure so it can be tested. */
	static float Daylight(float Hour);

	/** Time of day, 0-24. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night", meta = (ClampMin = "0", ClampMax = "24"))
	float Hour = 19.f;

	/** Real minutes for a full day; 0 stops the clock. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night", meta = (ClampMin = "0"))
	float DayLengthMinutes = 24.f;

	/** Compass direction the sun crosses the sky along. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night")
	float SunYaw = -40.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night", meta = (Units = "lux"))
	float SunIntensity = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night", meta = (Units = "lux"))
	float MoonIntensity = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night")
	FLinearColor MoonColor = FLinearColor(0.55f, 0.65f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night|Fog")
	float FogDensityDay = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night|Fog")
	float FogDensityNight = 0.05f;

	/** Light pollution: at night the height fog glows with the city's lights (warm sodium and neon). The fog is densest
	 *  low down, so the glow pools along the streets and round the feet of the buildings and fades with height. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night|Fog")
	FLinearColor CityGlowColor = FLinearColor(1.f, 0.62f, 0.38f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night|Fog", meta = (ClampMin = "0"))
	float CityGlowLuminance = 0.6f;

	/** Fog glow by day; black lets the sky atmosphere colour the fog (as L_Proto_01 is set up). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night|Fog")
	FLinearColor FogColorDay = FLinearColor::Black;

	/** Volumetric fog extinction scale: higher gives thicker light shafts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night|Fog")
	float VolumetricExtinction = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night")
	float SkyIntensityNight = 0.15f;

	/** Auto-exposure floor (EV100): without it the camera brightens night back up to dusk; higher keeps night darker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night|Exposure")
	float MinExposureEV100 = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night|Exposure")
	float MaxExposureEV100 = 15.f;

	/** Gets "Night" (0 day .. 1 night): the building material lights its windows with it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night|Scene")
	TObjectPtr<UMaterialParameterCollection> CityParameters;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night|Scene")
	TObjectPtr<ADirectionalLight> Sun;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night|Scene")
	TObjectPtr<AExponentialHeightFog> Fog;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Day Night|Scene")
	TObjectPtr<ASkyLight> Sky;

	/** Applies Hour to the sun, moon, fog and sky. */
	UFUNCTION(BlueprintCallable, Category = "Day Night")
	void Apply();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, Category = "Day Night")
	TObjectPtr<UDirectionalLightComponent> Moon;

	/** Unbound: holds the exposure range everywhere in the level. */
	UPROPERTY(VisibleAnywhere, Category = "Day Night")
	TObjectPtr<UPostProcessComponent> Exposure;

private:
	void FindScene();
};
