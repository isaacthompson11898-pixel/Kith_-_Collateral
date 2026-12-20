#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KCCityBlockout.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;

/** Layout knobs for one blockout area (all in cm). */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCBlockoutLayout
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (Units = "cm"))
	float StreetWidth = 1600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (Units = "cm"))
	float MinBlockSize = 5000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (Units = "cm"))
	float MaxBlockSize = 9000.f;

	/** Pavement kept clear inside each block, around every lot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (Units = "cm"))
	float Pavement = 300.f;

	/** Chance a block is left empty (plaza / open space). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "0", ClampMax = "1"))
	float PlazaChance = 0.08f;

	/** Most lots a block is split into (1 = one building per block). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "1", ClampMax = "4"))
	int32 MaxLotsPerBlock = 4;
};

/**
 * Prototype city blockout: fills a rectangular area with a street grid and box buildings (instanced, with collision).
 * Each lot is probed against the level, so buildings stand on whatever ground is there, skip existing buildings,
 * and are shortened to fit under any deck overhead. Regenerate from the Details panel or Python.
 * shortcut: boxes on a grid for gameplay blockout; replace with authored blocks / PCG when the city is designed.
 */
UCLASS()
class KITHCOLLATERAL_API AKCCityBlockout : public AActor
{
	GENERATED_BODY()

public:
	AKCCityBlockout();

	/** Splits the area (centred on origin, half-size AreaExtent) into building lots. Pure so it can be tested. */
	static TArray<FBox2D> ComputeLots(const FVector2D& AreaExtent, const FKCBlockoutLayout& Layout, int32 Seed);

	/**
	 * Picks one of Meshes for a lot, scaled uniformly so it keeps its proportions: each mesh is fitted inside the lot
	 * (quarter-turned if that fits better); among those between MinHeight and FreeHeight tall, the ones filling the lot
	 * best are favoured. If none fits, the best filler is shortened to FreeHeight. Returns the mesh index (INDEX_NONE if
	 * the lot can't take one) and its transform relative to the lot's centre at ground level, in the lot's frame.
	 */
	static int32 FitDetailBuilding(TConstArrayView<TObjectPtr<UStaticMesh>> Meshes, const FVector2D& LotSize, float FreeHeight,
		float MinHeight, FRandomStream& Stream, FTransform& OutLotRelative);

	/** How tall a building can stand on a lot (ground-level centre, rotation, half size) before hitting something: 0 if the lot is already built on. */
	static float FreeHeightAt(const UWorld* World, const FVector& GroundCenter, const FQuat& Rotation, const FVector2D& HalfExtent,
		float WantHeight, const AActor* Ignore);

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Blockout")
	void Regenerate();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Blockout")
	void Clear();

	/** Half-size of the area to fill, in actor space (X/Y). The actor sits at the reference ground height. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blockout", meta = (Units = "cm"))
	FVector2D AreaExtent = FVector2D(20000.f, 20000.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blockout")
	FKCBlockoutLayout Layout;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blockout", meta = (Units = "cm"))
	float MinHeight = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blockout", meta = (Units = "cm"))
	float MaxHeight = 9000.f;

	/** How far above / below the actor to search for ground under each lot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blockout", meta = (Units = "cm"))
	float GroundSearchUp = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blockout", meta = (Units = "cm"))
	float GroundSearchDown = 3000.f;

	/** Lots whose corners differ more than this in ground height are skipped (too steep). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blockout", meta = (Units = "cm"))
	float MaxGroundStep = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blockout")
	int32 Seed = 1;

	/** Unit cube (100 cm) used for every building. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blockout")
	TObjectPtr<UStaticMesh> BuildingMesh;

	/** Buildings are spread across these by height band (short to tall). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blockout")
	TArray<TObjectPtr<UMaterialInterface>> Materials;

	/** Finished building meshes (e.g. Cyberpunk_City background buildings) placed on some lots instead of a box. Scaled to the lot
	 *  footprint and kept close to their own proportions, so towers stay towers; a lot too low for one (deck overhead) gets a box. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blockout")
	TArray<TObjectPtr<UStaticMesh>> DetailBuildings;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blockout", meta = (ClampMin = "0", ClampMax = "1"))
	float DetailBuildingChance = 0.5f;

	UFUNCTION(BlueprintPure, Category = "Blockout")
	int32 GetBuildingCount() const;

protected:
	/** One instanced component per material band. */
	UPROPERTY(VisibleAnywhere, Category = "Blockout")
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Bands;

	/** One instanced component per DetailBuildings mesh. */
	UPROPERTY(VisibleAnywhere, Category = "Blockout")
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> DetailBands;

private:
	UHierarchicalInstancedStaticMeshComponent* GetBand(int32 Index);
	UHierarchicalInstancedStaticMeshComponent* GetDetailBand(int32 Index);
	bool FindGround(const FVector& WorldXY, float& OutZ) const;
	float FreeHeightAbove(const FBox2D& LocalLot, float GroundZ, float WantHeight) const;
};
