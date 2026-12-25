#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KC/KCFacade.h"
#include "KC/KCStreetLayout.h"
#include "KCGreyboxStreet.generated.h"

class AKCBuildingShell;
class UStaticMeshComponent;

/**
 * Greybox spike: one street lined with enterable buildings, laid out from a district profile, to walk and judge the feel.
 * shortcut: builds every interior up front and saves none of them; load the ground floor on approach (BLD-04) before a street gets long.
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

	/** Shops and signs for every building on the street. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street")
	FKCFacadeParams FacadeParams;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Street", meta = (Units = "cm", ClampMin = "500.0"))
	float StreetLength = 12000.f;

	/** Change for a different street with the same character. */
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
