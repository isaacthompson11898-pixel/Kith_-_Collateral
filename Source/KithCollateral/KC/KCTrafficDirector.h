#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KCTrafficDirector.generated.h"

class AKCShipPawn;
class UKCCityTuning;

/**
 * Ambient air traffic. At BeginPlay it collects every static mesh actor whose mesh name contains one of
 * MeshNameContains, lifts each from where it's parked to an altitude band, and flies it round its own looping route.
 * Routes are random waypoints inside the city area, each leg checked with a sweep so it avoids buildings and decks.
 * Most vehicles fly skyway loops round blocks of main streets at the city's lane heights (right-hand lanes through its
 * lane gates); the rest keep random loops in the altitude bands.
 * shortcut: fixed loops with no avoidance between vehicles; move to ZoneGraph lanes if traffic gets dense.
 */
UCLASS()
class KITHCOLLATERAL_API AKCTrafficDirector : public AActor
{
	GENERATED_BODY()

public:
	/** The city's numbers (studio DA_Tuning rule): at BeginPlay its fields overwrite this actor's same-named settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning")
	TObjectPtr<UKCCityTuning> Tuning;

	AKCTrafficDirector();

	/** Point on a closed Catmull-Rom loop through Points: segment Seg (from Points[Seg] to Points[Seg+1]) at T in [0,1]. Pure so it can be tested. */
	static FVector EvaluateLoop(const TArray<FVector>& Points, int32 Seg, float T);

	/** A skyway loop round the block of main streets from corner (KX, KY) spanning W x H streets (Spacing apart) at
	 *  Height: keeps LaneOffset to the right of each street's centre line (right-hand traffic, so each way has its own
	 *  lane), with a waypoint every Step so the curve stays straight down the street. Pure so it can be tested. */
	static void SkywayLoop(int32 KX, int32 KY, int32 W, int32 H, float Spacing, float Height, float LaneOffset, float Step, TArray<FVector>& Out);

	/** Share of vehicles that fly the skyway lanes over the main streets; the rest keep the high altitude bands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic|Skyways", meta = (ClampMin = "0", ClampMax = "1"))
	float SkywayShare = 0.7f;

	/** Distance right of a street's centre line that a lane runs (the city's lane gates are centred on it). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic|Skyways", meta = (Units = "cm"))
	float LaneOffset = 1500.f;

	/** Used when the level has no city streamer; with one, its main-street spacing and sky-sign heights are used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic|Skyways", meta = (Units = "cm"))
	float SkywaySpacing = 100000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic|Skyways")
	TArray<float> SkywayHeights = { 6000.f, 10000.f, 16000.f, 25000.f };

	/** Static mesh actors whose mesh name contains any of these become traffic. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic")
	TArray<FString> MeshNameContains = { TEXT("SM_ship"), TEXT("SM_flying_car") };

	/** Cruise altitude bands (min, max world Z in cm); each vehicle picks one it can climb to. Defaults sit between
	 *  L_Proto_01's blockout roofs and the deck above: ground, then decks at 702 / 909 / 1243 / 1418 m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic")
	TArray<FVector2D> AltitudeBands = { FVector2D(32000.f, 66000.f), FVector2D(80000.f, 88000.f), FVector2D(101000.f, 120000.f), FVector2D(134000.f, 139000.f), FVector2D(152000.f, 170000.f) };

	/** Where routes may go (X/Y). Invalid = the combined area of every city blockout in the level. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic")
	FBox RouteArea = FBox(ForceInit);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic", meta = (ClampMin = "3"))
	int32 MinWaypoints = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic", meta = (ClampMin = "3"))
	int32 MaxWaypoints = 9;

	/** Cruise speed of a small vehicle (cars) and a large one (ships); in between scales with size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic", meta = (Units = "cm/s"))
	float SmallVehicleSpeed = 4500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic", meta = (Units = "cm/s"))
	float LargeVehicleSpeed = 2500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic", meta = (Units = "deg"))
	float MaxBank = 25.f;

	/** Yaw of each mesh's nose relative to its X axis (e.g. 90 = nose along +Y). Unlisted meshes use 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic")
	TMap<FName, float> MeshNoseYaw;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic")
	int32 Seed = 7;

	UFUNCTION(BlueprintPure, Category = "Traffic")
	int32 GetFlyingCount() const { return Vehicles.Num(); }

	/** Nearest traffic vehicle (flying or parked, not already taken) whose bounds are within Range of Location. */
	UFUNCTION(BlueprintCallable, Category = "Traffic")
	AActor* FindVehicleNear(const FVector& Location, float Range) const;

	/** Takes Vehicle out of traffic and wraps it in a pilotable ship shell (VehiclePawnClass) that the player can board. */
	UFUNCTION(BlueprintCallable, Category = "Traffic")
	AKCShipPawn* MakePilotable(AActor* Vehicle);

	/** Pawn class wrapped around a vehicle when the player takes it (flight tuning lives there). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Traffic")
	TSubclassOf<AKCShipPawn> VehiclePawnClass;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	struct FVehicle
	{
		TWeakObjectPtr<AActor> Actor;
		TArray<FVector> Loop;
		FVector ClimbTarget;
		int32 Seg = 0;
		float T = 0.f;
		float Speed = 0.f;
		float NoseYaw = 0.f;
		float Bank = 0.f;
		bool bClimbing = true;
		/** After the climb, fly these points in order before joining the loop (skyways: across, then down into the lane). */
		TArray<FVector> Approach;
	};

	bool IsClear(const FVector& From, const FVector& To, float Radius) const;
	/** On failure, OutWhy says which step failed (for the log). */
	bool BuildRoute(FVehicle& Vehicle, float Radius, FRandomStream& Stream, FString& OutWhy) const;
	/** A skyway loop near the vehicle whose every leg (and the way down to it) is clear; false if none is found. */
	bool BuildSkywayRoute(FVehicle& Vehicle, float Radius, FRandomStream& Stream) const;

	float NoseYawFor(const AActor* Vehicle) const;

	TArray<FVehicle> Vehicles;
	/** Every traffic vehicle found at BeginPlay, flying or parked (also the route sweep's ignore list). */
	TArray<TWeakObjectPtr<AActor>> IgnoreActors;
	FBox Area;
};
