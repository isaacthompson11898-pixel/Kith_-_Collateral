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

	/** Wall to wall across the street. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (Units = "cm", ClampMin = "200.0"))
	float StreetWidth = 800.f;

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

	/** Hanging signs reach at most this share of the street's width, so opposite sides never meet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (ClampMin = "0.0", ClampMax = "0.45"))
	float SignReachShare = 0.4f;

	/** Pushes every building up from the real-world storey count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (ClampMin = "0.1"))
	float HeightScale = 1.5f;
};

/** One building on the street. The street runs along X with its centre line on Y = 0. */
USTRUCT(BlueprintType)
struct FKCStreetPlot
{
	GENERATED_BODY()

	/** Where along the street the plot starts. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	float Start = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	float Frontage = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	float Depth = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	int32 Storeys = 1;

	/** True for the +Y side of the street, false for the -Y side. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Street")
	bool bRightSide = true;
};

/** Lays out buildings along a street. Pure: same profile, length and seed give the same street. */
struct KITHCOLLATERAL_API FKCStreetGenerator
{
	static TArray<FKCStreetPlot> Generate(const FKCStreetProfile& Profile, float Length, int32 Seed);
};
