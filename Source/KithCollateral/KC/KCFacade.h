#pragma once

#include "CoreMinimal.h"
#include "KC/KCBuildingLayout.h"
#include "KCFacade.generated.h"

/** A kind of business: what its signs say, what colour they are, and how common it is. */
USTRUCT(BlueprintType)
struct FKCTrade
{
	GENERATED_BODY()

	/** Placeholder sign text, not a business name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade")
	FString SignText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade", meta = (ClampMin = "0"))
	int32 Weight = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade")
	FLinearColor Color = FLinearColor(1.f, 1.f, 1.f);

	FKCTrade() {}
	FKCTrade(const FString& InText, int32 InWeight, const FLinearColor& InColor) : SignText(InText), Weight(InWeight), Color(InColor) {}
};

/**
 * How the street side of a building is dressed. Defaults are Foundation; trade weights are the counts of real businesses
 * in central Sham Shui Po, Hong Kong (Docs/DISTRICT_PROFILES.md). The rest is set by eye.
 * shortcut: tunables live here, not DA_Tuning; move them when UKCTuning exists.
 */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCFacadeParams
{
	GENERATED_BODY()

	FKCFacadeParams();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade")
	bool bShopsAndSigns = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade")
	TArray<FKCTrade> Trades;

	/** Out of 100 shops: how many are open to walk into, and how many sell over a counter. The rest are shuttered. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade", meta = (ClampMin = "0", ClampMax = "100"))
	int32 OpenPercent = 50;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade", meta = (ClampMin = "0", ClampMax = "100"))
	int32 CounterPercent = 25;

	/** Top of the shop opening; the sign board fills the wall above it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade", meta = (Units = "cm", ClampMin = "200.0"))
	float ShopHeight = 240.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade", meta = (Units = "cm"))
	float CounterHeight = 90.f;

	/** Hanging signs for every 10 m of building front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade", meta = (ClampMin = "0.0"))
	float SignsPer10m = 6.f;

	/** Furthest a hanging sign sticks out over the street. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade", meta = (Units = "cm", ClampMin = "80.0"))
	float MaxSignReach = 280.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade", meta = (Units = "cm", ClampMin = "80.0"))
	float MaxSignTall = 450.f;

	/** Hanging signs stay between these heights: clear of heads below, and out of the way of rooftops above. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade", meta = (Units = "cm"))
	float LowestSign = 350.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facade", meta = (Units = "cm"))
	float HighestSign = 2100.f;
};

UENUM(BlueprintType)
enum class EKCShopFront : uint8
{
	Open,     // no wall: walk straight in
	Counter,  // waist-high counter with an opening above
	Shut,     // solid wall for now; reads as a closed shutter
};

/** A ground-floor room on the street, used as a shop. Covers NumCells cells from FirstCell along the side facing Dir. */
USTRUCT(BlueprintType)
struct FKCShop
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	FIntPoint Dir = FIntPoint(0, 0);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	FIntPoint FirstCell = FIntPoint(0, 0);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	int32 NumCells = 1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	EKCShopFront Front = EKCShopFront::Shut;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	int32 Trade = 0;
};

/** A box with writing on it, in the building's local space, measured along the facade, out over the street, and up. */
USTRUCT(BlueprintType)
struct FKCSign
{
	GENERATED_BODY()

	/** The way the wall behind it faces. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	FIntPoint Dir = FIntPoint(0, 0);

	/** Middle of the sign's back edge, on the wall. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	FVector2D WallPoint = FVector2D(0.0, 0.0);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	float Bottom = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	float Top = 0.f;

	/** Size along the facade. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	float Width = 0.f;

	/** How far it sticks out. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	float Reach = 0.f;

	/** True: hangs out over the street, read from along it. False: flat board above a shop. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	bool bHanging = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	int32 Trade = 0;
};

USTRUCT(BlueprintType)
struct FKCFacade
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	TArray<FKCShop> Shops;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Facade")
	TArray<FKCSign> Signs;

	/** Shop whose front includes this ground-floor cell's wall facing Dir, or null. */
	const FKCShop* FindShop(FIntPoint Cell, FIntPoint Dir) const;
};

/** Dresses the side of a building that has the street door, and any other sides on a street. Pure, and seeded by the building, so it never changes between visits. */
struct KITHCOLLATERAL_API FKCFacadeGenerator
{
	static FKCFacade Generate(const FKCBuildingLayout& Layout, const FKCFacadeParams& Params, const TArray<FIntPoint>& OtherStreetSides = TArray<FIntPoint>());

	/** Direction along a side that its shops and signs are measured in. */
	static FIntPoint Along(FIntPoint Dir) { return FIntPoint(-Dir.Y, Dir.X); }
};
