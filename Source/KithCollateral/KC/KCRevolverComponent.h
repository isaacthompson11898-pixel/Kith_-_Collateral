#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "KCRevolverComponent.generated.h"

class UInputAction;
class UInputMappingContext;
class UEnhancedInputComponent;
class USoundBase;

/** Six-round cylinder. Pure logic so it can be tested without a world. */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCMagazine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))
	int32 Capacity = 6;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
	int32 Rounds = 6;

	bool TryConsume() { if (Rounds <= 0) return false; --Rounds; return true; }
	bool IsFull() const { return Rounds >= Capacity; }
	void Refill() { Rounds = Capacity; }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKCOnRevolverFired, int32, RoundsLeft, bool, bHit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKCOnRevolverReloaded, int32, Rounds);

/**
 * Prototype revolver: attaches to the owner's hand, adds its own fire/reload input,
 * fires a camera-aimed hitscan shot that applies point damage and pushes physics bodies.
 * shortcut: tunables live on the component, not DA_Tuning; move them when the weapon system is designed (M2).
 */
UCLASS(ClassGroup = (KithCollateral), meta = (BlueprintSpawnableComponent))
class KITHCOLLATERAL_API UKCRevolverComponent : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
	UKCRevolverComponent();

	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void Fire();

	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void StartReload();

	UFUNCTION(BlueprintPure, Category = "Weapon")
	int32 GetRoundsLeft() const { return Magazine.Rounds; }

	UPROPERTY(BlueprintAssignable, Category = "Weapon")
	FKCOnRevolverFired OnFired;

	UPROPERTY(BlueprintAssignable, Category = "Weapon")
	FKCOnRevolverReloaded OnReloaded;

	/** Bone or socket on the owner's skeletal mesh; the component's relative transform is kept as the grip offset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Setup")
	FName HandSocket = TEXT("hand_r");

	UPROPERTY(EditAnywhere, Category = "Weapon|Input")
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(EditAnywhere, Category = "Weapon|Input")
	TObjectPtr<UInputAction> ReloadAction;

	UPROPERTY(EditAnywhere, Category = "Weapon|Input")
	TObjectPtr<UInputMappingContext> WeaponMappingContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Tuning")
	FKCMagazine Magazine;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Tuning")
	float Damage = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Tuning", meta = (Units = "cm"))
	float Range = 8000.f;

	/** Seconds between shots (double-action revolver pace). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Tuning", meta = (Units = "s"))
	float FireInterval = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Tuning", meta = (Units = "s"))
	float ReloadSeconds = 1.6f;

	/** Impulse applied to simulating physics bodies that are hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Tuning")
	float HitImpulse = 60000.f;

	/** Muzzle position in the gun mesh's local space; tune once the grip is set. Used if the mesh has no "Muzzle" socket. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Setup")
	FVector MuzzleOffset = FVector(-15.f, 0.f, 6.f);

	UPROPERTY(EditAnywhere, Category = "Weapon|FX")
	TObjectPtr<USoundBase> FireSound;

	UPROPERTY(EditAnywhere, Category = "Weapon|FX")
	TObjectPtr<USoundBase> DryFireSound;

	/** Draw the shot line and impact point (development builds only). */
	UPROPERTY(EditAnywhere, Category = "Weapon|FX")
	bool bDrawDebugShots = true;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);

	void BindInput(APlayerController* PC);
	void UnbindInput();
	void FinishReload();
	FVector GetMuzzleLocation() const;

	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> WeaponInput;

	TWeakObjectPtr<APlayerController> BoundController;
	FTimerHandle ReloadTimer;
	double LastFireTime = -1000.0;
	bool bReloading = false;
};
