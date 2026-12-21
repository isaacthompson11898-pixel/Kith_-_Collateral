#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "KC/KCCityStreamer.h"
#include "KCCityTuning.generated.h"

/**
 * The city's numbers in one place (the studio's DA_Tuning rule): the city streamer, traffic director and day-night actor
 * each point at one of these and, at BeginPlay, take every field whose name and type match one of their own settings.
 * Field names are the actors' setting names, so adding a tunable is one line here. A new asset starts from the actors'
 * defaults. Content references (meshes, materials, district rules) stay on the actors; only numbers live here.
 */
UCLASS(BlueprintType)
class KITHCOLLATERAL_API UKCCityTuning : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Copies every field of this asset onto Target's same-named, same-typed settings; returns how many it set. */
	UFUNCTION(BlueprintCallable, Category = "Tuning")
	int32 ApplyTo(UObject* Target) const;

	/** Takes Source's same-named, same-typed settings into this asset (used to seed a new one); returns how many. */
	UFUNCTION(BlueprintCallable, Category = "Tuning")
	int32 CopyFrom(const UObject* Source);

	virtual void PostInitProperties() override;

	// --- Streaming and the city's shape ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Streaming") FBox2D PlayableArea = FBox2D(ForceInit);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Streaming") float GroundZ = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Streaming") float TileSize = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Streaming") float LoadRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Streaming") float LookAheadSeconds = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Streaming") float UnloadMargin = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Streaming") float CollisionRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Streaming") int32 TilesPerFrame = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Streaming") int32 WorldSeed = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City") float MinHeight = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City") float MaxHeight = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City") FKCZoning Zoning;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City") FVector2D CityCenter = FVector2D::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City") float CoreRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City") float OutskirtsRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City") float EdgeDensity = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City") float EdgeMaxHeight = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City") float EdgeFootprint = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City") float OutlineWarp = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City") float OutlineNoiseSize = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City") float Clustering = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City") float ClusterNoiseSize = 0.f;

	// --- Terrace structure ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terraces") float DeckThickness = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terraces") float UpperDeckThickness = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terraces") float ArchDepth = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terraces") float ArchMaxSpan = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terraces") float PierWidth = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terraces") float EdgeBeamDepth = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terraces") float RailingHeight = 0.f;

	// --- Rail ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") int32 MetroEvery = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") int32 CommuterEvery = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") float MetroHeight = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") float CommuterHeight = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") float CrossingRise = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") float ViaductWidth = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") float ViaductDepth = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") float ViaductPierSpacing = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") float ViaductPierWidth = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") float PlatformLength = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") float PlatformWidth = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") float TrainSpeed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") float TrainDwell = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") int32 TrainHeadway = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") int32 MetroCars = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rail") int32 CommuterCars = 0;

	// --- Street detail and night ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detail") bool bEnableDetails = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detail") float DetailRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detail") float PavementWidth = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detail") int32 MaxLampLights = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detail") float LampLightRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detail") float LampLightIntensity = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detail") FLinearColor LampLightColor = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detail") float NightGlowAmount = 0.f;

	// --- Skyways, signs and air traffic ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skyways") TArray<float> SkySignHeights;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skyways") float SkySignSpacing = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skyways") float SkywayLaneOffset = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skyways") float LaneGateSpacing = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skyways") float PadShare = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Estates") float EstatePlazaShare = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Estates") float EstateTowerShare = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skyways") float SkyTrafficRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skyways") float SkyCarSpacing = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skyways") float SkyCarSpeed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skyways") float PadTrafficRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skyways") float PadCycle = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skyways") float PadLaneReach = 0.f;

	// --- Traffic director (the level's own vehicles) ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic") float SkywayShare = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic") float LaneOffset = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic") float SkywaySpacing = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic") TArray<float> SkywayHeights;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic") TArray<FVector2D> AltitudeBands;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic") int32 MinWaypoints = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic") int32 MaxWaypoints = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic") float SmallVehicleSpeed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic") float LargeVehicleSpeed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic") float MaxBank = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traffic") int32 Seed = 0;

	// --- Day and night ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day Night") float Hour = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day Night") float DayLengthMinutes = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day Night") float SunYaw = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day Night") float SunIntensity = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day Night") float MoonIntensity = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day Night") FLinearColor MoonColor = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day Night") float FogDensityDay = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day Night") float FogDensityNight = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day Night") float VolumetricExtinction = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day Night") float SkyIntensityNight = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day Night") float MinExposureEV100 = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day Night") float MaxExposureEV100 = 0.f;
};
