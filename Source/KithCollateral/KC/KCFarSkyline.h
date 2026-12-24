#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KCFarSkyline.generated.h"

class AKCCityStreamer;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialParameterCollection;
class UStaticMesh;

/**
 * The city beyond the load radius: cheap stand-in towers across the whole playable area, so the megacity fills the
 * horizon instead of ending a few kilometres out. Each cell of a coarse grid reads the streamer's own districts and
 * fade (tall core and towers, low slums and markets, wide low industry, open parks), so the far city matches the near
 * one. One instanced box mesh, no collision, no shadows. The tower material hides anything within the streamer's load
 * radius of the camera (MPC "FarNear"), so stand-ins never sit inside the real, streamed buildings.
 * shortcut: boxes only; swap in low-poly tower meshes or impostors when the skyline needs silhouettes.
 */
UCLASS()
class KITHCOLLATERAL_API AKCFarSkyline : public AActor
{
	GENERATED_BODY()

public:
	AKCFarSkyline();

	/** Stand-in towers for one grid cell (world XY box of the cell, its district rules already applied by the caller):
	 *  up to Slots towers, each in its own quarter of the cell, kept with probability Chance, Height in [MinH, MaxH].
	 *  Returns world boxes. Pure so it can be tested. */
	static void TowersForCell(const FBox2D& Cell, int32 Seed, float Chance, float MinH, float MaxH, float GroundZ, float FootprintShare,
		TArray<FBox>& Out);

	/** Lays out the whole skyline (runs once on the first tick of play, after the streamer has its tuning). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Far Skyline")
	void Build();

	UFUNCTION(BlueprintPure, Category = "Far Skyline")
	int32 GetTowerCount() const;

	/** The city it continues; the first one in the level when left empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Far Skyline")
	TObjectPtr<AKCCityStreamer> Streamer;

	/** Unit cube (100 cm, centred). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Far Skyline")
	TObjectPtr<UStaticMesh> TowerMesh;

	/** Should hide pixels nearer the camera than MPC "FarNear" and light windows with MPC "Night". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Far Skyline")
	TObjectPtr<UMaterialInterface> TowerMaterial;

	/** Gets "FarNear" (the streamer's load radius, or NearRadius). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Far Skyline")
	TObjectPtr<UMaterialParameterCollection> CityParameters;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Far Skyline", meta = (Units = "cm", ClampMin = "5000"))
	float CellSize = 25000.f;

	/** How much of its quarter-cell a stand-in tower covers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Far Skyline", meta = (ClampMin = "0.1", ClampMax = "1"))
	float FootprintShare = 0.6f;

	/** Stand-ins hidden within this distance of the camera; 0 = the streamer's load radius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Far Skyline", meta = (Units = "cm"))
	float NearRadius = 0.f;

protected:
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, Category = "Far Skyline")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Towers;

private:
	bool bBuilt = false;
};
