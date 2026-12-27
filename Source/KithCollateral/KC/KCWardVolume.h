#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KC/KCWorldSimSubsystem.h"
#include "KCWardVolume.generated.h"

class AKCCrowdAgent;
class UBoxComponent;

/**
 * One ward of a level, placed by hand over a greybox area (Morpheus/STREAMING.md build order step 3). It asks Morpheus
 * which ward it is, fills its streets with that ward's crowd, and lets Ren promote people out of it.
 * Crowd slots are fixed per ward, so the same spot is the same person every time the area loads.
 * Place its pivot on the street: the crowd stands on ground within StreetTolerance of the pivot's height.
 * shortcut: plain actors walking straight lines between open-sky points, not Mass crowds or Smart Object routines
 * (those are plugins: Tier 3, Isaac first). Tunables sit here until UKCTuning exists.
 */
UCLASS()
class KITHCOLLATERAL_API AKCWardVolume : public AActor
{
	GENERATED_BODY()

public:
	AKCWardVolume();

	/** A point inside the volume, on ground with open sky above it (a street, not inside a building). False if none found. */
	bool FindStreetSpot(uint32 Slot, uint32 Try, FVector& OutLocation) const;

	/** A street point for an agent's next walk: within WalkRange of From, with nothing in the way. */
	bool PickWalkTarget(const FVector& From, FRandomStream& Stream, FVector& OutLocation) const;

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Ward")
	void SpawnCrowd();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Ward")
	void ClearCrowd();

	/** The ward this volume is, once play starts. */
	UFUNCTION(BlueprintPure, Category = "Ward")
	FKCWardView GetWard() const { return Ward; }

	/** Inside the volume's box. */
	bool Contains(const FVector& WorldLocation) const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward")
	EKCLevel Level = EKCLevel::Foundation;

	/** Which ward this is, e.g. FND-Q1-N-HOUSING_STACK-MID (`KC.Ward.List 0`). Empty: the level's busiest populated ward. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward")
	FString WardCode;

	/** Crowd for a typical ward of the level; scaled by how busy this ward is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward", meta = (ClampMin = "0"))
	int32 BaseCrowd = 30;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward", meta = (ClampMin = "0"))
	int32 MaxCrowd = 60;

	/** Size of the area. The box stands on the pivot: it reaches StreetBelow under it and the rest above. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward", meta = (Units = "cm"))
	FVector HalfSize = FVector(6000.f, 5500.f, 1500.f);

	/** How far from the pivot's height ground still counts as this street (kerbs, slopes; not signs or roofs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward", meta = (Units = "cm"))
	float StreetTolerance = 300.f;

	/** Points with anything overhead lower than this are indoors or under cover, so not street. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward", meta = (Units = "cm"))
	float OpenSkyCheck = 4000.f;

	/** Farthest an agent walks in one go. Short walks along the street, not across the block. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward", meta = (Units = "cm"))
	float WalkRange = 2500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward")
	TSubclassOf<AKCCrowdAgent> AgentClass;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "Ward")
	TObjectPtr<UBoxComponent> Area;

private:
	bool StreetAt(const FVector2D& Local, FVector& OutLocation) const;

	UPROPERTY(VisibleInstanceOnly, Category = "Ward")
	FKCWardView Ward;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AKCCrowdAgent>> Agents;
};
