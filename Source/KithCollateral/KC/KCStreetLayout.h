#pragma once

#include "CoreMinimal.h"
#include "KCStreetLayout.generated.h"

/** A spread of sizes: about one in ten is below Low, half are below Typical, one in ten is above High. */
USTRUCT(BlueprintType)
struct FKCSpread
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street")
	float Low = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street")
	float Typical = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street")
	float High = 0.f;

	FKCSpread() {}
	FKCSpread(float InLow, float InTypical, float InHigh) : Low(InLow), Typical(InTypical), High(InHigh) {}

	/** Size at a point in the spread, 0 to 1. Never goes past Low or High, so no outliers. */
	float At(double Unit) const;
};

/**
 * What makes a district's streets feel like that district. Defaults are Foundation: plots and lanes as measured in
 * Sham Shui Po, Hong Kong, with a narrower street and taller buildings by design. See Docs/DISTRICT_PROFILES.md.
 * shortcut: tunables live here, not DA_Tuning; move them when UKCTuning exists.
 */
USTRUCT(BlueprintType)
struct FKCStreetProfile
{
	GENERATED_BODY()

	/** Wall to wall across the main streets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (Units = "cm", ClampMin = "200.0"))
	float StreetWidth = 800.f;

	/** Wall to wall across the side streets that divide the area further. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (Units = "cm", ClampMin = "200.0"))
	float SideStreetWidth = 500.f;

	/** Longest a block of buildings gets before a street is cut through it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (Units = "cm", ClampMin = "1000.0"))
	float MaxBlockLength = 7500.f;

	/** Out of 100 places where streets could cross: how many do. The others become T-junctions, which close off the view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (ClampMin = "0", ClampMax = "100"))
	int32 CrossroadPercent = 50;

	/** Width of the lanes that cut between rows of buildings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (Units = "cm"))
	FKCSpread LaneWidth = FKCSpread(180.f, 310.f, 660.f);

	/** Length of an unbroken row of buildings before a lane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (Units = "cm"))
	FKCSpread RowLength = FKCSpread(2250.f, 5460.f, 9690.f);

	/** Building width along the street. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (Units = "cm"))
	FKCSpread Frontage = FKCSpread(450.f, 530.f, 1630.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (Units = "cm"))
	FKCSpread Depth = FKCSpread(1380.f, 1840.f, 2160.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street")
	FKCSpread Storeys = FKCSpread(4.f, 9.f, 14.f);

	/** Plots are a whole number of these, plus PlotWall, so neighbours' walls meet. Match FKCBuildingParams::CellSize. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (Units = "cm", ClampMin = "200.0"))
	float PlotStep = 220.f;

	/** Match the building's WallThickness. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (Units = "cm", ClampMin = "0.0"))
	float PlotWall = 20.f;

	/** Hanging signs reach at most this share of the street's width, so opposite sides never meet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (ClampMin = "0.0", ClampMax = "0.45"))
	float SignReachShare = 0.4f;

	/** Pushes every building up from the real-world storey count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (ClampMin = "0.1"))
	float HeightScale = 1.5f;
};

/** One building. Its front wall runs from Corner along its local X, with the building behind it along local Y. */
USTRUCT(BlueprintType)
struct FKCStreetPlot
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	FVector2D Corner = FVector2D(0.0, 0.0);

	/** Quarter turns of yaw, 0 to 3. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	int32 QuarterTurns = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	float Frontage = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	float Depth = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	int32 Storeys = 1;

	/** Corner buildings also have a street along their local X = 0 side, or the side opposite. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	bool bStreetAtLowX = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	bool bStreetAtHighX = false;

	/** Width of the narrowest street this building faces; limits its signs. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	float NarrowestStreet = 0.f;

	/** The ground this plot covers. */
	FBox2D Bounds() const;
};

/** A few blocks of buildings with the streets between them. Covers (0, 0) to the size asked for. */
USTRUCT(BlueprintType)
struct FKCNeighbourhood
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	TArray<FKCStreetPlot> Plots;

	/** The open ground of each street. They touch or cross at junctions. */
	TArray<FBox2D> Streets;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	int32 Crossroads = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	int32 TJunctions = 0;
};

/**
 * Lays out streets, then fills each block with two rows of buildings back to back and a lane behind them.
 * Pure: same profile, size and seed give the same neighbourhood. A main street runs round the outside.
 */
struct KITHCOLLATERAL_API FKCStreetGenerator
{
	static FKCNeighbourhood Generate(const FKCStreetProfile& Profile, FVector2D Size, int32 Seed);
};
