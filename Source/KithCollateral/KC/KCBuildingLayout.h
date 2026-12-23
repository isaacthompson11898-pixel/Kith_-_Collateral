#pragma once

#include "CoreMinimal.h"
#include "KCBuildingLayout.generated.h"

/** What one grid cell of a building floor is. */
UENUM(BlueprintType)
enum class EKCCellType : uint8
{
	Outside,   // not part of the interior (outside the footprint, or sealed off)
	Room,
	Corridor,
	Elevator,
	Stairs,
};

/** How much interior a footprint is big enough for. */
UENUM(BlueprintType)
enum class EKCLayoutTier : uint8
{
	None,          // footprint smaller than one cell: nothing to build
	SingleRoom,    // too small for the core: one room, one storey, no elevator or stairs
	CoreAndLobby,  // core fits, but too little floor to divide: core plus one open lobby per floor
	Full,          // core, corridors and rooms
};

/**
 * Layout numbers for building interiors.
 * shortcut: tunables live here, not DA_Tuning; move them when UKCTuning exists.
 */
USTRUCT(BlueprintType)
struct FKCBuildingParams
{
	GENERATED_BODY()

	/** Side of one layout cell. The core is 3 cells (elevator + 2 stair cells) plus a 3-cell lobby. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (Units = "cm", ClampMin = "200.0"))
	float CellSize = 400.f;

	/** Floor-to-floor height. Storeys = exterior height / this, rounded down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (Units = "cm", ClampMin = "250.0"))
	float StoreyHeight = 350.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "1"))
	int32 MaxStoreys = 60;

	/** Footprints with fewer usable cells than this get core + lobby only, no rooms. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "6"))
	int32 MinFullCells = 12;

	/** No room cell is further than this many cells from a corridor; extra corridors are cut to keep it true. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "1"))
	int32 MaxRoomDepth = 3;

	/** Rooms larger than this are split, when a split leaves every part with corridor access. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "1"))
	int32 MaxRoomCells = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "1"))
	int32 MinRoomCells = 2;
};

/** The exterior facts an interior is generated from. Points are in the building's local space. */
USTRUCT(BlueprintType)
struct FKCBuildingFootprint
{
	GENERATED_BODY()

	/** Outline of the building at ground level, in order (either winding). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<FVector2D> Points;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (Units = "cm"))
	float Height = 1400.f;

	/** Where the street door is. The entrance is cut in the outer wall nearest this point. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	FVector2D EntrancePoint = FVector2D(0.0, 0.0);
};

/** A door in the wall between Cell and Cell + Dir. */
USTRUCT(BlueprintType)
struct FKCLayoutDoor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FIntPoint Cell = FIntPoint(0, 0);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FIntPoint Dir = FIntPoint(0, 0);
};

USTRUCT(BlueprintType)
struct FKCFloorLayout
{
	GENERATED_BODY()

	/** GridSize.X * GridSize.Y entries, row by row. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<EKCCellType> Cells;

	/** Room number per cell; -1 for anything that is not a room. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<int32> RoomIds;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	int32 RoomCount = 0;

	/** Interior doors: one per room, plus the elevator and stair doors. The street door is on the layout. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<FKCLayoutDoor> Doors;
};

/**
 * The permanent structure of one building: generated once on first entry, then saved and never regenerated.
 * Plain data so it can be saved, tested and drawn without a world.
 */
USTRUCT(BlueprintType)
struct FKCBuildingLayout
{
	GENERATED_BODY()

	/** Generator version that made this layout. Saved layouts keep theirs when the generator changes. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	int32 Version = 0;

	/** Hash of the footprint this was generated from, to detect a building whose exterior changed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	int32 FootprintHash = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	EKCLayoutTier Tier = EKCLayoutTier::None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FIntPoint GridSize = FIntPoint(0, 0);

	/** Local-space position of the minimum corner of cell (0, 0). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FVector2D GridOrigin = FVector2D(0.0, 0.0);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	float CellSize = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	float StoreyHeight = 0.f;

	/** Core cells: the same on every floor so the shaft and stairwell line up. Unused below the CoreAndLobby tier. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FIntPoint ElevatorCell = FIntPoint(0, 0);

	/** Stair cell next to the elevator; the stair door and floor landing are here. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FIntPoint StairCellA = FIntPoint(0, 0);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FIntPoint StairCellB = FIntPoint(0, 0);

	/** Step from a core cell to its lobby cell. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FIntPoint LobbyDir = FIntPoint(0, 0);

	/** Street door, ground floor: Cell is inside, Cell + Dir is outside the footprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FKCLayoutDoor Entrance;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<FKCFloorLayout> Floors;

	bool HasCore() const { return Tier == EKCLayoutTier::CoreAndLobby || Tier == EKCLayoutTier::Full; }
	bool InGrid(FIntPoint C) const { return C.X >= 0 && C.Y >= 0 && C.X < GridSize.X && C.Y < GridSize.Y; }
	int32 CellIndex(FIntPoint C) const { return C.Y * GridSize.X + C.X; }

	/** Cell type on a floor; Outside for anything off the grid. */
	EKCCellType CellAt(int32 Floor, FIntPoint C) const
	{
		return InGrid(C) ? Floors[Floor].Cells[CellIndex(C)] : EKCCellType::Outside;
	}

	/** True when a door (interior, or the street door on the ground floor) sits between A and its neighbour B. */
	bool HasDoorBetween(int32 Floor, FIntPoint A, FIntPoint B) const;

	/** True when a person can step from A to its neighbour B without a wall in the way. */
	bool IsOpenBetween(int32 Floor, FIntPoint A, FIntPoint B) const;
};

/** Generates and checks building layouts. Pure: no world, no engine randomness, same input gives the same layout. */
struct KITHCOLLATERAL_API FKCBuildingGenerator
{
	/** Bump when a change would alter the layout produced for an existing footprint. */
	static const int32 GeneratorVersion = 1;

	/** Stable hash of the footprint outline, height and entrance, to the nearest centimetre. */
	static int32 HashFootprint(const FKCBuildingFootprint& Footprint);

	/** Builds the layout for a footprint. Seeded only by the footprint, so a building always gets the same interior. */
	static FKCBuildingLayout Generate(const FKCBuildingFootprint& Footprint, const FKCBuildingParams& Params);

	/**
	 * Checks the rules every layout must meet: every interior cell on every floor can be walked to from the
	 * street door (via the stairs above ground), every room has a door onto a corridor, and the core is intact.
	 */
	static bool Validate(const FKCBuildingLayout& Layout, FString& OutError);
};
