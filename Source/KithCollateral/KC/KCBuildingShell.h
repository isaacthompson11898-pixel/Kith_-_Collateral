#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "KC/KCBuildingLayout.h"
#include "KC/KCFacade.h"
#include "KCBuildingShell.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UTextRenderComponent;

/**
 * Every building layout generated so far, keyed by building id. Grows as the player enters more buildings.
 * shortcut: its own save slot, read and written whole per building; fold into the game save when that exists.
 */
UCLASS()
class KITHCOLLATERAL_API UKCBuildingSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TMap<FName, FKCBuildingLayout> Layouts;
};

/**
 * Greybox spike: turns a footprint into a walkable blank interior made of cubes.
 * The first build generates the layout and saves it; every later build loads the saved one, so the building stays as found.
 * shortcut: builds in place at BeginPlay; move the build to the moment the player enters; it stays in place, inside the real exterior.
 * shortcut: the elevator cell has a door and a floor slab on every storey; no open shaft or car yet.
 */
UCLASS()
class KITHCOLLATERAL_API AKCBuildingShell : public AActor
{
	GENERATED_BODY()

public:
	AKCBuildingShell();

	/** Loads this building's saved layout, or generates and saves one, then builds the blocks. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Building")
	void BuildInterior();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Building")
	void ClearInterior();

	/** Dev only: drops this building's saved layout so the next build generates a new one. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Building")
	void ForgetSavedLayout();

	/** Save key for this building. Must be unique and stable; falls back to the actor's name when unset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	FName BuildingId;

	/** Outline, height and street door, in this actor's local space. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	FKCBuildingFootprint Footprint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building|Tuning")
	FKCBuildingParams Params;

	/** Shopfronts and signs on the street side. Not saved: they come back the same from the building's footprint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building|Tuning")
	FKCFacadeParams FacadeParams;

	/** Sides besides the one with the street door that also face a street: (-1, 0), (1, 0), (0, -1) or (0, 1) in local space. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<FIntPoint> OtherStreetSides;

	/** Material for signs. Its "Color" parameter is set per trade; swap in a glowing one for neon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	TObjectPtr<UMaterialInterface> SignMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building|Tuning", meta = (Units = "cm", ClampMin = "5.0"))
	float WallThickness = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building|Tuning", meta = (Units = "cm", ClampMin = "5.0"))
	float FloorThickness = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building|Tuning", meta = (Units = "cm", ClampMin = "80.0"))
	float DoorWidth = 140.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building|Tuning", meta = (Units = "cm", ClampMin = "180.0"))
	float DoorHeight = 220.f;

	/** Depth of the stair landings; also how wide the opening from the lobby is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building|Tuning", meta = (Units = "cm", ClampMin = "100.0"))
	float StairLanding = 130.f;

	UPROPERTY(EditAnywhere, Category = "Building")
	bool bBuildOnBeginPlay = true;

	/** Off: generate fresh every time and touch no save file (for trying footprints in the editor). */
	UPROPERTY(EditAnywhere, Category = "Building")
	bool bUseSavedLayout = true;

	/** The layout currently built. */
	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FKCBuildingLayout Layout;

	/** Shops and signs on the current building. */
	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FKCFacade Facade;

	/** True when the current layout was loaded from the save, false when it was generated just now. */
	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	bool bLayoutCameFromSave = false;

protected:
	virtual void BeginPlay() override;

private:
	FName GetBuildingKey() const;
	void BuildGeometry();
	void BuildSigns();
	void AddSignText(const FVector& Location, const FRotator& Facing, const FString& Text, float LetterHeight);
	void BuildStairs(int32 Floor, int32 NumFloors);
	void AddBox(const FVector& Center, const FVector& Size, const FQuat& Rotation = FQuat::Identity);
	/** A wall piece along the edge of Cell facing Dir, between two offsets along that edge and two heights. */
	void AddWallSpan(FIntPoint Cell, FIntPoint Dir, float From, float To, float ZBottom, float ZTop);
	/** A sloped slab whose top surface runs from Bottom to Top. */
	void AddRamp(const FVector& Bottom, const FVector& Top, float Width);
	FVector2D CellCenter(FIntPoint Cell) const;

	UPROPERTY(VisibleAnywhere, Category = "Building")
	TObjectPtr<UInstancedStaticMeshComponent> Blocks;

	/** One per trade colour. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> SignBoxes;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextRenderComponent>> SignTexts;

	TArray<FTransform> PendingBlocks;
};
