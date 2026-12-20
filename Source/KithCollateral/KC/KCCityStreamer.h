#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KC/KCCityBlockout.h"
#include "KCCityStreamer.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;

/**
 * Procedural city beyond the hand-built core, generated in tiles only when the player comes near (Minecraft-style chunks).
 * Each tile's buildings come from a seed made of its grid coordinates, so a tile left behind and revisited rebuilds
 * exactly as before, without saving anything. Nothing is generated outside PlayableArea, and lots that overlap the
 * city blockouts or other level geometry (the megastructure, decks, arches) are skipped.
 * shortcut: flat ground at GroundZ and pack buildings only; add ground probing, roads and props when districts are designed.
 */
UCLASS()
class KITHCOLLATERAL_API AKCCityStreamer : public AActor
{
	GENERATED_BODY()

public:
	AKCCityStreamer();

	/** Tiles whose centre is within Radius of Location and inside Area, nearest first. Pure so it can be tested. */
	static TArray<FIntPoint> TilesAround(const FVector2D& Location, float Radius, float TileSize, const FBox2D& Area);

	/** The same tile always gets the same seed. */
	static int32 TileSeed(const FIntPoint& Tile, int32 WorldSeed);

	/** Loads tiles within the load radius of Location and unloads far ones; at most MaxTiles generated (all if <= 0). */
	void UpdateAround(const FVector& Location, float Speed, int32 MaxTiles);

	UFUNCTION(BlueprintPure, Category = "City Streamer")
	int32 GetLoadedTileCount() const { return Tiles.Num(); }

	UFUNCTION(BlueprintPure, Category = "City Streamer")
	int32 GetBuildingCount() const;

	/** World-space XY limits of the planet's playable area; no tile is generated outside it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer")
	FBox2D PlayableArea = FBox2D(FVector2D(-1500000.f), FVector2D(1500000.f));

	/** Top of the ground the tiles stand on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer", meta = (Units = "cm"))
	float GroundZ = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer", meta = (Units = "cm", ClampMin = "10000"))
	float TileSize = 100000.f;

	/** Tiles generate within this distance of the camera, plus LookAheadSeconds of travel at the current speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer", meta = (Units = "cm"))
	float LoadRadius = 400000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer", meta = (Units = "s"))
	float LookAheadSeconds = 8.f;

	/** Tiles unload beyond the load radius times this, so tiles at the edge don't flicker in and out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer", meta = (ClampMin = "1.05"))
	float UnloadMargin = 1.3f;

	/** Only tiles this close have collision; farther ones are visual only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer", meta = (Units = "cm"))
	float CollisionRadius = 150000.f;

	/** Tiles generated per frame (spreads the cost so flying doesn't hitch). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer", meta = (ClampMin = "1"))
	int32 TilesPerFrame = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer")
	FKCBlockoutLayout Layout;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer")
	TArray<TObjectPtr<UStaticMesh>> Buildings;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer", meta = (Units = "cm"))
	float MinHeight = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer", meta = (Units = "cm"))
	float MaxHeight = 36000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer")
	int32 WorldSeed = 1;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

private:
	struct FTile
	{
		TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Parts;
		bool bCollision = false;
	};

	void LoadTile(const FIntPoint& Tile);
	void UnloadTile(const FIntPoint& Tile);
	void SetTileCollision(FTile& Tile, bool bEnable);
	UHierarchicalInstancedStaticMeshComponent* TakeComponent(UStaticMesh* Mesh);
	FVector2D TileCenter(const FIntPoint& Tile) const;
	bool IsExcluded(const FBox2D& WorldLot) const;

	TMap<FIntPoint, FTile> Tiles;
	/** Emptied components kept for reuse. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Pool;
	/** Keeps the tile components referenced for GC (FTile isn't a UStruct). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> InUse;
	/** XY bounds of the hand-built city blockouts. */
	TArray<FBox2D> Exclusions;
	FVector LastViewLocation = FVector::ZeroVector;
	bool bHasLastView = false;
};
