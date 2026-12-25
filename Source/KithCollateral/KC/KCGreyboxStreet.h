#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KC/KCFacade.h"
#include "KC/KCStreetLayout.h"
#include "KCGreyboxStreet.generated.h"

class AKCBuildingShell;
class UStaticMeshComponent;

/**
 * Greybox spike: a few blocks of enterable buildings with streets, side streets and junctions, laid out from a district profile.
 * shortcut: builds every interior up front and saves none of them; load the ground floor on approach (BLD-04) before an area gets large.
 */
UCLASS()
class KITHCOLLATERAL_API AKCGreyboxStreet : public AActor
{
	GENERATED_BODY()

public:
	AKCGreyboxStreet();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Street")
	void BuildStreet();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Street")
	void ClearStreet();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street")
	FKCStreetProfile Profile;

	/** Shops and signs for every building. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street")
	FKCFacadeParams FacadeParams;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (Units = "cm"))
	FVector2D Size = FVector2D(11000.0, 10000.0);

	/** Change for different streets with the same character. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street")
	int32 Seed = 1;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Street")
	TObjectPtr<UStaticMeshComponent> Ground;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AKCBuildingShell>> Buildings;
};
