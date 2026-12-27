#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Templates/UniquePtr.h"
#include "KCWorldSimSubsystem.generated.h"

namespace morpheus { class Simulation; }

/** Mirethe's levels, bottom to top (morpheus::District). */
UENUM(BlueprintType)
enum class EKCLevel : uint8
{
	Foundation,
	Undertrack,
	FreightlineDocks,
	HaloRow,
	GlasswaterExchange
};

/** Something Ren did to a person that matters (Morpheus/STREAMING.md 4.1). Bumping and walking past don't count. */
UENUM(BlueprintType)
enum class EKCInteraction : uint8
{
	Scanned,
	Questioned,
	Violence,
	Helped,
	Witnessed
};

/** A ward as the game shows it. */
USTRUCT(BlueprintType)
struct FKCWardView
{
	GENERATED_BODY()

	/** -1 when there is no ward. */
	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	int32 Id = -1;

	/** "FND-Q1-N-HOUSING_STACK-MID" */
	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	FString Code;

	/** "Ward 1 North, Housing Stack" */
	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	EKCLevel Level = EKCLevel::Foundation;

	/** Has residents and stories; the rest are crowd only. */
	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	bool bPopulated = false;

	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	bool bOutskirts = false;

	/** How much busier than a typical ward of its level (0.25 to 3); scales the crowd. */
	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	float CrowdScale = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	int32 Residents = 0;
};

/** What the visor shows for one person in a ward's crowd (STREAMING.md 4.5). */
USTRUCT(BlueprintType)
struct FKCCrowdReadout
{
	GENERATED_BODY()

	/** Promoted and at large: on the Known faces list. */
	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	bool bKnown = false;

	/** "dock hand, no record", or the resident's name. */
	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	FString Title;

	/** Empty in the crowd; job and ward once known. */
	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	FString Detail;

	/** Empty in the crowd; the one line they remember of Ren once known. */
	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	FString Memory;

	/** Coat colour, 0 to 6. */
	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	int32 Tint = 0;
};

/** The result of a meaningful interaction with someone in the crowd. */
USTRUCT(BlueprintType)
struct FKCPromoteResult
{
	GENERATED_BODY()

	/** They are a resident now (or already were). */
	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	bool bPromoted = false;

	/** Met before: already a resident, or back from fading with their memories. */
	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	bool bKnownBefore = false;

	/** Why not: crowd_only_ward, ward_budget or pool_empty. The world still heard about it. */
	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	FString Refused;

	UPROPERTY(BlueprintReadOnly, Category = "Ward")
	FKCCrowdReadout Readout;
};

/**
 * Owns the Morpheus world for this game session and answers the ward questions: which ward is this, who is in its
 * crowd, and what happens when Ren deals with one of them. Rules live in Morpheus; this only converts.
 * shortcut: starts a new world from a fixed seed on first use; save and load wait for Morpheus/PLAN.md D4.
 */
UCLASS()
class KITHCOLLATERAL_API UKCWorldSimSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	/** Throws away the current world and starts another. Same seed, same world. */
	UFUNCTION(BlueprintCallable, Category = "World Sim")
	void StartNewWorld(int64 Seed);

	/** Moves the world on by whole days (debug; play advances by shifts on contract close, lifts and rest). */
	UFUNCTION(BlueprintCallable, Category = "World Sim")
	void AdvanceDays(int32 Days);

	UFUNCTION(BlueprintPure, Category = "World Sim|Wards")
	FKCWardView GetWard(int32 WardId) const;

	/** The ward a point of a level is in. Id is -1 outside the grid. */
	UFUNCTION(BlueprintPure, Category = "World Sim|Wards")
	FKCWardView GetWardAt(EKCLevel Level, const FVector& WorldLocation) const;

	/** The ward a placed ward volume stands for: its code if it names one of the level's wards, else the level's busiest populated ward. */
	UFUNCTION(BlueprintPure, Category = "World Sim|Wards")
	FKCWardView ResolveWardVolume(EKCLevel Level, const FString& WardCode) const;

	/** Who stands in crowd slot Slot of a ward, as the visor shows them. The same slot is the same person every visit. */
	UFUNCTION(BlueprintPure, Category = "World Sim|Wards")
	FKCCrowdReadout GetCrowdReadout(int32 WardId, int32 Slot) const;

	/** Ren dealt with this person in a way that matters: they become a resident, within the promotion budgets. */
	UFUNCTION(BlueprintCallable, Category = "World Sim|Wards")
	FKCPromoteResult Interact(int32 WardId, int32 Slot, EKCInteraction Why);

	/** City-wide promotions left today. */
	UFUNCTION(BlueprintPure, Category = "World Sim|Wards")
	int32 GetPromotionsLeft() const;

	/** Promoted residents at large: Ren's Known faces. */
	UFUNCTION(BlueprintPure, Category = "World Sim|Wards")
	TArray<FKCCrowdReadout> GetKnownFaces() const;

	/** One line per ward of a level, for the debug console. */
	TArray<FString> DescribeWards(EKCLevel Level) const;

private:
	morpheus::Simulation& Sim() const;

	struct FSimDeleter
	{
		void operator()(morpheus::Simulation* Sim) const;
	};
	/** Created on first use. Mutable so a read can start the world. */
	mutable TUniquePtr<morpheus::Simulation, FSimDeleter> SimInstance;
};
