#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KC/KCCityBlockout.h"
#include "KCCityStreamer.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UKCCityTuning;
class UInstancedStaticMeshComponent;
class USpotLightComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UMaterialParameterCollection;
class UStaticMesh;

/** City district types (phase 1 zoning). */
UENUM(BlueprintType)
enum class EKCDistrict : uint8
{
	Core,
	Residential,
	Slum,
	Market,
	Industrial,
	DataCenter,
	Park,
	Arena,
	Undercity,	// Kowloon-style slum packed under a terrace deck
};

/** Building footprints composed from box, round and prism pieces (phase 2). */
UENUM(BlueprintType)
enum class EKCShape : uint8
{
	Box,
	Slab,		// long thin apartment block (Seoul)
	LShape,
	TShape,
	Triangle,
	Round,		// cylinder, sometimes in shrinking tiers
	PodiumTower,	// wide low base with a tower on it (Singapore, Shenzhen)
	Stepped,	// setbacks: tiers shrinking as they rise
};

/** One piece of a composed building, relative to the plot centre at ground level (Size is world-aligned). */
struct FKCShapePart
{
	enum EPrimitive : uint8 { Box, Round, Prism };
	EPrimitive Primitive = Box;
	FVector Center = FVector::ZeroVector;
	FVector Size = FVector::ZeroVector;
	/** Prism and ramps: turn about Z in degrees. */
	float Yaw = 0.f;
	/** Ramps only: slope in degrees (Size.X is then the length along the slope). */
	float Pitch = 0.f;
};

/** Reorients a pack mesh so its front points along +X, with Z up. Native dimensions are retained. */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCCityAttachment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Detail")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Detail")
	float Yaw = 0.f;
};

/** How one district type builds its lots. */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCDistrictProfile
{
	GENERATED_BODY()

	/** Meshes to pick from; empty = the streamer's general Buildings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District")
	TArray<TObjectPtr<UStaticMesh>> Buildings;

	/** Equipment placed at native scale beside the building, inside a reserved service yard. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District|Service yard")
	TArray<TObjectPtr<UStaticMesh>> ServiceYardMeshes;

	/** Strip reserved along the plot's +Y edge, including a clear 4 m access lane. Zero disables yards. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District|Service yard", meta = (Units = "cm", ClampMin = "0"))
	float ServiceYardWidth = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District|Detail")
	FKCCityAttachment Entrance;

	/** Wall-mounted equipment on exposed faces of composed box buildings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District|Detail")
	TArray<FKCCityAttachment> WallDetails;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District|Detail")
	TArray<FKCCityAttachment> Signs;

	/** Shopfront bays (front along +X, width along Y) lined up along every face at each walkable level, a door bay in
	 *  the middle of each run; when set they replace the single Entrance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District|Detail")
	TArray<FKCCityAttachment> Storefronts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District|Detail")
	TArray<FKCCityAttachment> StorefrontDoors;

	/** Over each shopfront bay, as wide as one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District|Detail")
	TArray<FKCCityAttachment> Awnings;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District|Detail")
	TArray<TObjectPtr<UStaticMesh>> RoofDetails;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District|Detail")
	TObjectPtr<UStaticMesh> StreetLamp;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District|Detail")
	TArray<TObjectPtr<UStaticMesh>> StreetFurniture;

	/** False = open ground (parks, arenas): the lots are left empty for later dressing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District")
	bool bBuild = true;

	/** Multiplies the chance a lot is built on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District", meta = (ClampMin = "0"))
	float Density = 1.f;

	/** Tallest building here (cm); the city's own height fade still applies below it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District", meta = (Units = "cm"))
	float MaxHeight = 36000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District", meta = (Units = "cm"))
	float MinHeight = 1200.f;

	/** Splits each lot into Plots x Plots smaller plots (slums, markets): 1 = one building per lot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District", meta = (ClampMin = "1", ClampMax = "6"))
	int32 Plots = 1;

	/** Gap between plots when a lot is split. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District", meta = (Units = "cm"))
	float AlleyWidth = 300.f;

	/** Chance a plot gets a composed shape (from Shapes) instead of one of Buildings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District", meta = (ClampMin = "0", ClampMax = "1"))
	float ShapeShare = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District")
	TArray<EKCShape> Shapes;

	/** Buildings here are at least this share of the height available (e.g. 0.75 packs the undercity up to the deck). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District", meta = (ClampMin = "0", ClampMax = "1"))
	float MinFill = 0.f;

	/** Share of each plot a building may cover (1 = fill it). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "District", meta = (ClampMin = "0.1", ClampMax = "1"))
	float Footprint = 1.f;
};

/** Where each district type goes. Districts are Voronoi cells; each cell's type follows its place in the city's fade. */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCZoning
{
	GENERATED_BODY()

	/** Typical district width. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning", meta = (Units = "cm"))
	float DistrictSize = 80000.f;

	/** Cells nearer the centre than this (in outskirts 0..1) are Core. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning", meta = (ClampMin = "0", ClampMax = "1"))
	float CoreUntil = 0.12f;

	/** Cells beyond this are the outer industrial belt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning", meta = (ClampMin = "0", ClampMax = "1"))
	float IndustrialFrom = 0.55f;

	/** Shares of non-core cells (anywhere) that are parks, and of inner cells that are sports arenas. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning", meta = (ClampMin = "0", ClampMax = "1"))
	float ParkShare = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning", meta = (ClampMin = "0", ClampMax = "1"))
	float ArenaShare = 0.03f;

	/** Of the low city between core and belt: shares that are slums and markets (the rest residential). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning", meta = (ClampMin = "0", ClampMax = "1"))
	float SlumShare = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning", meta = (ClampMin = "0", ClampMax = "1"))
	float MarketShare = 0.1f;

	/** Of the outer belt: shares that are data centres and industry (the rest thin residential). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning", meta = (ClampMin = "0", ClampMax = "1"))
	float DataCenterShare = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning", meta = (ClampMin = "0", ClampMax = "1"))
	float IndustrialShare = 0.55f;

	/** Share of housing, slum and market districts raised into terraces next to the core (a deck over the district with
	 *  an undercity below and a new district on top). Parks and arenas stay on the ground, so ~0.9 terraces ~80% of the low city. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Terraces", meta = (ClampMin = "0", ClampMax = "1"))
	float TerraceShare = 0.9f;

	/** Terraces thin out with distance from the city centre: full share out to here... */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Terraces", meta = (Units = "cm"))
	float TerraceFadeStart = 400000.f;

	/** ...and none from here on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Terraces", meta = (Units = "cm"))
	float TerraceFadeEnd = 1500000.f;

	/** Main streets: open corridors every MainStreetSpacing in X and Y (on tile edges), MainStreetWidth wide. Nothing is
	 *  built in them and terrace decks stop at their edges, leaving long canyons open to the sky between terraces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Main streets", meta = (Units = "cm"))
	float MainStreetSpacing = 100000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Main streets", meta = (Units = "cm"))
	float MainStreetWidth = 6000.f;

	/** Upper terrace layer, ~40 storeys up under the megastructure's decks: share of districts near the core that get one
	 *  (patchy: never over parks, arenas or industry), fading to none at UpperFadeEnd. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Upper terraces", meta = (ClampMin = "0", ClampMax = "1"))
	float UpperShare = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Upper terraces", meta = (Units = "cm"))
	float UpperFadeStart = 300000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Upper terraces", meta = (Units = "cm"))
	float UpperFadeEnd = 1000000.f;

	/** Upper deck height range: about 37-42 storeys. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Upper terraces", meta = (Units = "cm"))
	float UpperMinHeight = 12000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Upper terraces", meta = (Units = "cm"))
	float UpperMaxHeight = 13600.f;

	/** Share of upper-terrace plots with one tower rising from the level below through the upper deck. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Upper terraces", meta = (ClampMin = "0", ClampMax = "1"))
	float UpperThroughShare = 0.15f;

	/** Roadway splits: upper decks also stop at corridors every UpperSplitSpacing (on top of the main streets), so they
	 *  read as separate sections with open roadways between them. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Upper terraces", meta = (Units = "cm"))
	float UpperSplitSpacing = 50000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Upper terraces", meta = (Units = "cm"))
	float UpperSplitWidth = 3000.f;

	/** Deck height range: 10 to 20 storeys, so terraces sit inside the skyline rather than above it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Terraces", meta = (Units = "cm"))
	float TerraceMinHeight = 3200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Terraces", meta = (Units = "cm"))
	float TerraceMaxHeight = 6400.f;

	/** Share of terrace plots with one building rising from the ground through the deck (two street levels, Chongqing-style). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Terraces", meta = (ClampMin = "0", ClampMax = "1"))
	float TwoLevelShare = 0.2f;

	/** Share of terrace plots given a switchback ramp from the street up to the deck, so the terraces can be walked onto. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Terraces", meta = (ClampMin = "0", ClampMax = "1"))
	float RampShare = 0.06f;

	/** What's on top of a terrace: shares of towers (core district: keeps the skyline tall), parks (leisure), arenas (sport),
	 *  markets and manufacturing; the rest residential. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Terraces", meta = (ClampMin = "0", ClampMax = "1"))
	float TopTowerShare = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Terraces", meta = (ClampMin = "0", ClampMax = "1"))
	float TopParkShare = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Terraces", meta = (ClampMin = "0", ClampMax = "1"))
	float TopArenaShare = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Terraces", meta = (ClampMin = "0", ClampMax = "1"))
	float TopMarketShare = 0.13f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zoning|Terraces", meta = (ClampMin = "0", ClampMax = "1"))
	float TopIndustrialShare = 0.1f;
};

/** One district cell: its ground district and, if terraced, the deck and what's on top. */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCDistrictCell
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Zoning")
	EKCDistrict Ground = EKCDistrict::Core;

	UPROPERTY(BlueprintReadOnly, Category = "Zoning")
	bool bTerrace = false;

	/** District on the deck (terraces only). */
	UPROPERTY(BlueprintReadOnly, Category = "Zoning")
	EKCDistrict Top = EKCDistrict::Residential;

	/** Deck top above the ground (terraces only). */
	UPROPERTY(BlueprintReadOnly, Category = "Zoning", meta = (Units = "cm"))
	float DeckHeight = 0.f;

	/** Has an upper terrace (~40 storeys), over the ground district or over the lower terrace's top. */
	UPROPERTY(BlueprintReadOnly, Category = "Zoning")
	bool bUpper = false;

	UPROPERTY(BlueprintReadOnly, Category = "Zoning")
	EKCDistrict UpperTop = EKCDistrict::Residential;

	UPROPERTY(BlueprintReadOnly, Category = "Zoning", meta = (Units = "cm"))
	float UpperDeckHeight = 0.f;
};

/** Spare instanced components for one mesh. */
USTRUCT()
struct FKCStreamerPool
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Spare;
};

/**
 * Procedural city beyond the hand-built core, generated in tiles only when the player comes near (Minecraft-style chunks).
 * Each tile's buildings come from a seed made of its grid coordinates, so a tile left behind and revisited rebuilds
 * exactly as before, without saving anything. Nothing is generated outside PlayableArea, and lots that overlap the
 * city blockouts or other level geometry (the megastructure, decks, arches) are skipped.
 * Around CityCenter the city fades from full-height, every-lot blocks to a sparse scatter of small buildings at the edge;
 * noise bends the outline into lobes and gathers outskirts buildings into settlements. Zoning splits the city into
 * districts (core, residential, slum, market, industrial, data centre, park, arena), each building its own way,
 * mixing pack buildings with composed shapes (L, T, triangle, round, podium towers, setbacks). Some low-city districts
 * are terraces: a deck 10-20 storeys up with its own district on top, a Kowloon-style undercity below and switchback
 * ramps from the street up to the deck. A patchy upper layer of terraces ~40 storeys up, split into sections by roadways,
 * sits over some of them and over plain districts. Decks are built like the hand-built megastructure terraces: thick
 * slabs carried by the buildings packed under them, with an arch under each open edge and a pier only where a lot has
 * nothing else holding it up; open edges are pulled back to the pavement and carry an edge beam and a railing.
 * Ground-level blockouts that have buildings are left alone; clear one to let the streamer build there instead.
 * shortcut: flat ground at GroundZ and pack buildings only; add ground probing, roads and props when districts are designed.
 */
UCLASS()
class KITHCOLLATERAL_API AKCCityStreamer : public AActor
{
	GENERATED_BODY()

public:
	/** The city's numbers (studio DA_Tuning rule): at BeginPlay its fields overwrite this actor's same-named settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning")
	TObjectPtr<UKCCityTuning> Tuning;

	AKCCityStreamer();

	/** Tiles whose centre is within Radius of Location and inside Area, nearest first. Pure so it can be tested. */
	static TArray<FIntPoint> TilesAround(const FVector2D& Location, float Radius, float TileSize, const FBox2D& Area);

	/** 0 inside CoreRadius of the city centre, easing to 1 at OutskirtsRadius and beyond. Pure so it can be tested. */
	static float OutskirtsAlpha(float DistanceFromCenter, float CoreRadius, float OutskirtsRadius);

	/** At world XY Point: how far into the outskirts it is (0 core .. 1 edge, with the outline bent by noise) and the chance a lot there is built on. */
	void EvaluateFalloff(const FVector2D& Point, float& OutOutskirts, float& OutBuildChance) const;

	/** Pieces of a Shape building filling PlotSize (centred on the origin) up to Height. Pure so it can be tested. */
	static void ComposeShape(EKCShape Shape, const FVector2D& PlotSize, float Height, FRandomStream& Stream, TArray<FKCShapePart>& Out);

	/** A switchback ramp filling a plot (centred on the origin) from the ground up to Rise: two lanes of slopes no steeper
	 *  than MaxSlope degrees, joined by landings at the plot's ends; the top landing reaches the plot edge. Pure so it can be tested. */
	static void ComposeRamp(const FVector2D& PlotSize, float Rise, float MaxSlope, TArray<FKCShapePart>& Out);

	/** District type for a cell at Outskirts (0..1) given the cell's two fixed random rolls (0..1). Pure so it can be tested. */
	static EKCDistrict ChooseDistrict(float Outskirts, float RollUse, float RollMix, const FKCZoning& Zoning);

	/** Raises a ground district into a terrace (undercity below, Top district on a deck DeckHeight up) from the cell's fixed rolls. Pure so it can be tested. */
	static FKCDistrictCell ChooseCell(float Outskirts, float DistanceFromCenter, float RollUse, float RollMix, float RollTerrace, float RollTop,
		float RollDeck, float RollUpper, float RollUpperTop, float RollUpperDeck, const FKCZoning& Zoning);

	/** Box clipped back to the edges of any corridor (Width wide, every Spacing in X and Y) it reaches into; empty if it lies inside one. Pure so it can be tested. */
	static FBox2D ClipToCorridors(const FBox2D& Box, float Spacing, float Width);

	/** ClipToCorridors with the main streets. */
	static FBox2D ClipToMainStreets(const FBox2D& Box, const FKCZoning& Zoning) { return ClipToCorridors(Box, Zoning.MainStreetSpacing, Zoning.MainStreetWidth); }

	/** The district cell at world XY Point (nearest district cell centre). */
	UFUNCTION(BlueprintPure, Category = "City Streamer|Zoning")
	FKCDistrictCell CellAt(const FVector2D& Point) const;

	/** The ground-level district at world XY Point. */
	UFUNCTION(BlueprintPure, Category = "City Streamer|Zoning")
	EKCDistrict DistrictAt(const FVector2D& Point) const { return CellAt(Point).Ground; }

	/** The same tile always gets the same seed. */
	static int32 TileSeed(const FIntPoint& Tile, int32 WorldSeed);

	/** Rail carried by main street K (counted from the origin along either axis): 0 none, 1 metro, 2 commuter. Pure so it can be tested. */
	static int32 RailKind(int32 K, int32 MetroEvery, int32 CommuterEvery);

	/** Loads tiles within the load radius of Location and unloads far ones; at most MaxTiles generated (all if <= 0). */
	void UpdateAround(const FVector& Location, float Speed, int32 MaxTiles);

	UFUNCTION(BlueprintPure, Category = "City Streamer")
	int32 GetLoadedTileCount() const { return Tiles.Num(); }

	UFUNCTION(BlueprintPure, Category = "City Streamer")
	int32 GetBuildingCount() const;

	/** World-space XY limits of the planet's playable area; no tile is generated outside it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer")
	FBox2D PlayableArea = FBox2D(FVector2D(-3000000.f), FVector2D(3000000.f));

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

	/** Nearby tiles gain facade and street detail. Rebuilding a tile uses the normal TilesPerFrame budget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Detail")
	bool bEnableDetails = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Detail", meta = (Units = "cm", ClampMin = "10000"))
	float DetailRadius = 100000.f;

	/** Reserved inside each lot, so furniture and signs cannot take space from the road or another building. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Detail", meta = (Units = "cm", ClampMin = "0"))
	float PavementWidth = 450.f;

	/** Dedicated box meshes with road, paving and metal-trim materials. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Detail")
	TObjectPtr<UStaticMesh> RoadPiece;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Detail")
	TObjectPtr<UStaticMesh> PavementPiece;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Detail")
	TObjectPtr<UStaticMesh> FacadeTrimPiece;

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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Zoning")
	FKCZoning Zoning;

	/** Pieces for composed buildings, one per facade material; the same index across the three lists is the same facade.
	 *  Each must be a 100 cm piece centred on its origin (engine Cube / Cylinder, SM_KC_Prism). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Shapes")
	TArray<TObjectPtr<UStaticMesh>> BoxPieces;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Shapes")
	TArray<TObjectPtr<UStaticMesh>> RoundPieces;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Shapes")
	TArray<TObjectPtr<UStaticMesh>> PrismPieces;

	/** Terrace deck slab (a 100 cm centred piece); empty = the first box piece. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Terraces")
	TObjectPtr<UStaticMesh> DeckPiece;

	/** Lower deck slab depth; thick like the hand-built megastructure decks (~6.6 m at their lowest level). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Terraces", meta = (Units = "cm"))
	float DeckThickness = 600.f;

	/** Upper deck slab depth (the hand-built decks higher up are 20-37 m deep). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Terraces", meta = (Units = "cm"))
	float UpperDeckThickness = 1500.f;

	/** Decks are carried the way the hand-built terraces are: by the buildings packed under them, and by an arch spanning
	 *  each open edge (feet at the edge's ends). This mesh spans its X axis and rises along Z; empty = no arches. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Terraces")
	TObjectPtr<UStaticMesh> ArchPiece;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Terraces", meta = (Units = "cm"))
	float ArchDepth = 300.f;

	/** Open edges in line are joined into one run and spanned by arches no longer than this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Terraces", meta = (Units = "cm", ClampMin = "1000"))
	float ArchMaxSpan = 15000.f;

	/** A lot with nothing under its deck (no building, no ramp) gets one pier this wide at its centre. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Terraces", meta = (Units = "cm"))
	float PierWidth = 800.f;

	/** Public transport runs down the middle of the main streets: every MetroEvery-th street carries a metro viaduct,
	 *  every CommuterEvery-th a commuter line instead (0 = none). Stations stand at every main-street crossing on a metro
	 *  line (1 km apart) and where a commuter line crosses another line, with platforms either side and a stair-and-lift
	 *  tower from the street, shared by both lines at an interchange. Inside CoreRadius and the hand-built blockouts the
	 *  lines run underground and only the station entrances show. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (ClampMin = "0"))
	int32 MetroEvery = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (ClampMin = "0"))
	int32 CommuterEvery = 6;

	/** Viaduct deck top over the street; lines running along Y sit CrossingRise higher so crossings clear each other. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (Units = "cm"))
	float MetroHeight = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (Units = "cm"))
	float CommuterHeight = 3600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (Units = "cm"))
	float CrossingRise = 900.f;

	/** Two tracks wide (track centres a quarter of this either side of the middle). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (Units = "cm"))
	float ViaductWidth = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (Units = "cm"))
	float ViaductDepth = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (Units = "cm", ClampMin = "500"))
	float ViaductPierSpacing = 3000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (Units = "cm"))
	float ViaductPierWidth = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (Units = "cm"))
	float PlatformLength = 15000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (Units = "cm"))
	float PlatformWidth = 400.f;

	/** Viaducts, platforms and station towers; empty = the deck piece. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit")
	TObjectPtr<UStaticMesh> TransitPiece;

	/** One train car at its own size, length along X; empty = no trains. Trains run to a fixed timetable worked out from
	 *  the clock (nothing saved): one every TrainHeadway stops each way, dwelling TrainDwell at every stop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit")
	TObjectPtr<UStaticMesh> TrainPiece;

	/** Average speed between stops (it eases in and out of them). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (Units = "cm/s", ClampMin = "100"))
	float TrainSpeed = 2200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (Units = "s"))
	float TrainDwell = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (ClampMin = "1"))
	int32 TrainHeadway = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (ClampMin = "1"))
	int32 MetroCars = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Transit", meta = (ClampMin = "1"))
	int32 CommuterCars = 4;

	/** How far a train has run along its line by Time: whole stop-to-stop hops plus the eased part of the current one,
	 *  standing at a stop for Dwell at the start of each hop. Pure so it can be tested. */
	static double TrainTravel(double Time, float StopSpacing, float Speed, float Dwell);

	/** Moves the trains within LoadRadius of View to where the timetable puts them at Time. */
	void UpdateTrains(const FVector& View, double Time);

	/** Street lamps near the player get real lights (instanced lamps can't carry their own): a pool of spotlights moved
	 *  onto the nearest lamp heads, so they light the street and the volumetric fog. Shadowless to stay cheap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Detail|Lamps", meta = (ClampMin = "0"))
	int32 MaxLampLights = 32;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Detail|Lamps", meta = (Units = "cm"))
	float LampLightRadius = 6000.f;

	/** Where the bulb is on the lamp mesh, in its own space (the Cyberpunk City lamp's head, at the end of its arm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Detail|Lamps")
	FVector LampLightOffset = FVector(0.f, 70.f, 530.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Detail|Lamps", meta = (Units = "lm"))
	float LampLightIntensity = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Detail|Lamps")
	FLinearColor LampLightColor = FLinearColor(1.f, 0.78f, 0.55f);

	/** Signs for air traffic: boards (holograms) hung over every main street at each of SkySignHeights, every
	 *  SkySignSpacing along it, on alternate edges, two-sided to face traffic both ways. Front along +X (Yaw turns it). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Sky Signs")
	TArray<FKCCityAttachment> SkySigns;

	/** Heights above the ground, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Sky Signs")
	TArray<float> SkySignHeights = { 6000.f, 10000.f, 16000.f, 25000.f };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Sky Signs", meta = (Units = "cm"))
	float SkySignSpacing = 20000.f;

	/** Skyway lanes run this far right of each main street's centre line, at SkySignHeights (traffic flies them). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Skyways", meta = (Units = "cm"))
	float SkywayLaneOffset = 1500.f;

	/** Lane gate (open frame, opening centred 700 cm over its base, width along X): one per lane every LaneGateSpacing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Skyways")
	TObjectPtr<UStaticMesh> LaneGatePiece;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Skyways", meta = (Units = "cm"))
	float LaneGateSpacing = 50000.f;

	/** Rooftop landing pad (origin at its base centre); goes on PadShare of composed buildings with a roof wide enough. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Skyways")
	TObjectPtr<UStaticMesh> LandingPadPiece;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Skyways", meta = (ClampMin = "0", ClampMax = "1"))
	float PadShare = 0.15f;

	/** Family estates: with halls set, every park-topped terrace becomes a walled compound instead of an empty deck. Each
	 *  lot is a courtyard facing -Y: wings round the edge, the gate in the middle of the -Y side, a main hall at the back
	 *  and side halls where there's room. Pieces keep their own size (wings stretch a little to close the edge); Yaw turns
	 *  a mesh so its length runs along X and its front faces -Y. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Estates")
	TArray<FKCCityAttachment> EstateHalls;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Estates")
	TArray<FKCCityAttachment> EstateWings;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Estates")
	FKCCityAttachment EstateGate;

	/** Stands alone in the middle of a plaza lot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Estates")
	TArray<FKCCityAttachment> EstatePavilions;

	/** Share of estate lots left as open plazas (walled, a pavilion in the middle, no halls). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Estates", meta = (ClampMin = "0", ClampMax = "1"))
	float EstatePlazaShare = 0.25f;

	/** Share of estate lots given one core-district tower instead of a courtyard. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Estates", meta = (ClampMin = "0", ClampMax = "1"))
	float EstateTowerShare = 0.08f;

	/** Ambient air traffic (instanced, worked out from the clock like the trains): streams of cars down both skyway lanes of
	 *  every main street at each SkySignHeights, and cars landing on, parking at and leaving the rooftop pads. Yaw is the
	 *  mesh's nose direction (90 = nose along +Y). Empty = none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Air Traffic")
	TArray<FKCCityAttachment> SkyCars;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Air Traffic", meta = (Units = "cm"))
	float SkyTrafficRadius = 150000.f;

	/** Gap between cars in a lane. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Air Traffic", meta = (Units = "cm", ClampMin = "1000"))
	float SkyCarSpacing = 20000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Air Traffic", meta = (Units = "cm/s"))
	float SkyCarSpeed = 3000.f;

	/** Pads within this reach have a car coming in, parked or leaving, each on its own cycle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Air Traffic", meta = (Units = "cm"))
	float PadTrafficRadius = 100000.f;

	/** One pad cycle: in from the lane, down, parked, up, back out to the lane (70 s), then the pad stands empty for the rest. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Air Traffic", meta = (Units = "s"))
	float PadCycle = 90.f;

	/** How far up the lane a pad car leaves it, and down it the car rejoins. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Air Traffic", meta = (Units = "cm"))
	float PadLaneReach = 20000.f;

	/** One car in the sky: where it is, which way its nose points, which of SkyCars it is. */
	struct FSkyCar
	{
		FVector Location;
		float Yaw;
		int32 Mesh;
	};

	/** Lane cars within Radius of View at Time: right-hand streams, LaneOffset either side of each main street (Spacing
	 *  apart) at each height, CarSpacing apart at Speed, with a little jitter and the odd gap. Pure so it can be tested. */
	static void SkyLaneCars(const FVector2D& View, float Radius, float Spacing, TConstArrayView<float> Heights, float LaneOffset,
		float CarSpacing, float Speed, double Time, int32 MeshCount, TArray<FSkyCar>& Out);

	/** Where a pad's car is at Time (its cycle shifted by Phase seconds); false while the pad is empty. The car leaves the
	 *  lane at LaneIn, flies to above the pad at the lane's height (8 s), eases down onto Pad (12 s), parks (30 s), eases
	 *  up (12 s) and flies out to LaneOut (8 s). Yaw follows the way it flies; parked, it keeps its landing heading. Pure so it can be tested. */
	static bool PadCarPose(double Time, float Phase, float Cycle, const FVector& Pad, const FVector& LaneIn, const FVector& LaneOut, FVector& OutLocation, float& OutYaw);

	/** Places the air traffic near View at Time. */
	void UpdateSkyTraffic(const FVector& View, double Time);

	/** Cars placed by the last UpdateSkyTraffic, for tests. */
	int32 GetSkyCarCount() const;

	/** Pack-building materials whose windows should light only at night: streamed buildings get a dynamic copy whose
	 *  NightGlowParameter follows CityParameters' "Night" (the day-night actor), scaled by NightGlowAmount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Night")
	TArray<TObjectPtr<UMaterialInterface>> NightGlowMaterials;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Night")
	FName NightGlowParameter = TEXT("Emission");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Night")
	float NightGlowAmount = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Night")
	TObjectPtr<UMaterialParameterCollection> CityParameters;

	/** The hand-built city's buildings light their windows with the night too: every static mesh in the level using a
	 *  NightGlowMaterials entry gets the same shared dynamic copy as the streamed buildings (done at BeginPlay). */
	void GlowLevelBuildings();

	/** Sets the night glow (0 day .. 1 night) on every streamed building using NightGlowMaterials. */
	void ApplyNightGlow(float Night);

	/** Puts the lamp lights on the lamps nearest View (lamps within LampLightRadius, closest first). */
	void UpdateLampLights(const FVector& View);

	/** Lamp lights currently lit, for tests. */
	int32 GetLitLampCount() const;

	/** Open deck edges (nothing beyond at the same level) get an edge beam this deep under the deck and a railing on it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Terraces", meta = (Units = "cm"))
	float EdgeBeamDepth = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Terraces", meta = (Units = "cm"))
	float RailingHeight = 110.f;

	/** Railing panel (rails and posts in one mesh, 4 m long, posts every 2 m), stretched no further than its own length. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Terraces")
	TObjectPtr<UStaticMesh> RailingPiece;

	/** Per-district building rules; a district with no entry builds like the general city (Buildings, full lots). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Zoning")
	TMap<EKCDistrict, FKCDistrictProfile> Districts;

	/** Centre of the metropolis (world XY). Buildings thin out and shrink with distance from it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Outskirts")
	FVector2D CityCenter = FVector2D::ZeroVector;

	/** Full density and height out to here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Outskirts", meta = (Units = "cm"))
	float CoreRadius = 300000.f;

	/** By here the city has faded to the edge values; they hold out to the playable area's edge. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Outskirts", meta = (Units = "cm"))
	float OutskirtsRadius = 1800000.f;

	/** Share of lots built on at the edge (1 = every lot). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Outskirts", meta = (ClampMin = "0", ClampMax = "1"))
	float EdgeDensity = 0.12f;

	/** Tallest building at the edge (MaxHeight at the core). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Outskirts", meta = (Units = "cm"))
	float EdgeMaxHeight = 2500.f;

	/** Share of the lot a building's footprint may use at the edge; smaller footprints keep small buildings in proportion. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Outskirts", meta = (ClampMin = "0.1", ClampMax = "1"))
	float EdgeFootprint = 0.4f;

	/** How much the city's outline bends in and out (0 = a perfect circle, 0.35 = lobes reaching about a third further or nearer). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Outskirts", meta = (ClampMin = "0", ClampMax = "0.9"))
	float OutlineWarp = 0.35f;

	/** Size of the outline's lobes and inlets. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Outskirts", meta = (Units = "cm"))
	float OutlineNoiseSize = 900000.f;

	/** How strongly outskirts buildings gather into settlements instead of spreading evenly (0 = even). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Outskirts", meta = (ClampMin = "0", ClampMax = "1"))
	float Clustering = 0.8f;

	/** Size of those settlements. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "City Streamer|Outskirts", meta = (Units = "cm"))
	float ClusterNoiseSize = 150000.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

private:
	struct FTile
	{
		TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Parts;
		bool bCollision = false;
		bool bDetailed = false;
	};

	void LoadTile(const FIntPoint& Tile, bool bDetailed);
	/** The tile's share of the skyway lane gates (lines on its -X and -Y edges). */
	void BuildLaneGates(const FIntPoint& Tile, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into);
	/** The tile's share of the air-traffic signs over the main streets (lines on its -X and -Y edges). */
	void BuildSkySigns(const FIntPoint& Tile, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into);
	/** The tile's share of the rail network: the lines on its -X and -Y edges and the station at its min corner. */
	void BuildTransit(const FIntPoint& Tile, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into);
	void UnloadTile(const FIntPoint& Tile);
	void SetTileCollision(FTile& Tile, bool bEnable);
	UHierarchicalInstancedStaticMeshComponent* TakeComponent(UStaticMesh* Mesh);
	FVector2D TileCenter(const FIntPoint& Tile) const;
	/** Adds parts (box pieces in their own frames, e.g. a ramp) at Origin, all with Mesh. */
	void PlaceParts(TConstArrayView<FKCShapePart> Parts, const FVector& Origin, UStaticMesh* Mesh,
		TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into);
	/** Adds a box piece instance filling World (min/max) to the tile. */
	void AddBox(UStaticMesh* Mesh, const FBox& World, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into);
	/** Builds a composed shape on one plot; false if there's no room or no pieces. */
	bool BuildShape(const FBox2D& Plot, float BaseZ, const FKCDistrictProfile& Rules, float HeightCap, float MinHeightHere, float Footprint,
		FRandomStream& Picks, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into);
	/** Builds one plot (world XY box) with the given meshes and limits; false if nothing fitted. */
	bool BuildPlot(const FBox2D& Plot, float BaseZ, TConstArrayView<TObjectPtr<UStaticMesh>> Meshes, const FKCDistrictProfile& Rules, float HeightCap, float MinHeightHere, float Footprint,
		FRandomStream& Picks, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into);
	void BuildServiceYard(const FBox2D& Yard, float BaseZ, float HeightCap, const FKCDistrictProfile& Rules, int32 Seed,
		TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into);
	void AddDetail(UStaticMesh* Mesh, const FTransform& Transform, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into);
	/** One estate courtyard on Lot at BaseZ (see EstateHalls); rolls come from the lot's own stream. */
	void BuildEstate(const FBox2D& Lot, float BaseZ, FRandomStream& Rolls, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into);
	void DressShape(TConstArrayView<FKCShapePart> Parts, const FVector& Ground, float HeightCap, const FKCDistrictProfile& Rules,
		TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into);
	void DressStreet(const FBox2D& Lot, const FBox2D& Inner, float BaseZ, float HeightCap, const FKCDistrictProfile& Rules,
		TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into);
	/** Doors on both long faces at every walkable level (LotLevels) the building reaches, and signs stacked up its faces. */
	void DressFaces(TConstArrayView<FBox> Solids, const FKCDistrictProfile& Rules,
		TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into);
	/** Walkable levels of the lot being built: the street and any decks over it. */
	TArray<float, TInlineAllocator<3>> LotLevels;
	bool IsExcluded(const FBox2D& WorldLot) const;
	/** Rail runs underground in the core and under the hand-built city. */
	bool IsUnderground(const FVector2D& Point, float Reach) const;
	/** Deck top of the rail line on main street K running along Axis (0 = along X); <= 0 when it carries none. */
	float RailTop(int32 Axis, int32 K) const;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Trains;
	UPROPERTY(Transient)
	TArray<TObjectPtr<USpotLightComponent>> LampLights;
	/** The dynamic copy of each NightGlowMaterials entry, shared by every streamed building that uses it. */
	UPROPERTY(Transient)
	TMap<TObjectPtr<UMaterialInterface>, TObjectPtr<UMaterialInstanceDynamic>> NightGlows;
	float LastNight = 1.f;
	/** The shared night-glow copy of Material, or null if it isn't one of NightGlowMaterials. */
	UMaterialInstanceDynamic* NightGlowFor(UMaterialInterface* Material);
	/** One per SkyCars entry. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> SkyCarParts;
	float LampLightTimer = 0.f;

	TMap<FIntPoint, FTile> Tiles;
	/** Emptied components kept for reuse, by mesh: a static component's mesh can't change once registered in play. */
	UPROPERTY(Transient)
	TMap<TObjectPtr<UStaticMesh>, FKCStreamerPool> Pool;
	/** Keeps the tile components referenced for GC (FTile isn't a UStruct). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> InUse;
	/** XY bounds of the hand-built city blockouts. */
	TArray<FBox2D> Exclusions;
	FVector LastViewLocation = FVector::ZeroVector;
	bool bHasLastView = false;
};
