#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "KCRevolverComponent.generated.h"

class UInputAction;
class UInputMappingContext;
class UEnhancedInputComponent;
class USoundBase;
class UAnimSequenceBase;
class USpringArmComponent;
class UCameraComponent;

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

	/** Aim stance: face the camera direction, slow down, pull the camera over the shoulder, raise the gun. */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Aim")
	void StartAim();

	UFUNCTION(BlueprintCallable, Category = "Weapon|Aim")
	void StopAim();

	UFUNCTION(BlueprintPure, Category = "Weapon|Aim")
	bool IsAiming() const { return bAiming; }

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
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(EditAnywhere, Category = "Weapon|Input")
	TObjectPtr<UInputMappingContext> WeaponMappingContext;

	/** Looped on AimSlot while aiming. shortcut: full-body slot, so legs hold the pose while walking; move to an upper-body layered blend in the anim BP when locomotion is built. */
	UPROPERTY(EditAnywhere, Category = "Weapon|Aim")
	TObjectPtr<UAnimSequenceBase> AimPose;

	UPROPERTY(EditAnywhere, Category = "Weapon|Aim")
	FName AimSlot = TEXT("DefaultSlot");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aim", meta = (Units = "cm"))
	float AimArmLength = 160.f;

	/** Over-the-shoulder offset of the camera boom while aiming. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aim")
	FVector AimSocketOffset = FVector(0.f, 55.f, 60.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aim", meta = (Units = "deg"))
	float AimFieldOfView = 70.f;

	/** Fraction of normal walk speed while aiming. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aim", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float AimWalkSpeedScale = 0.45f;

	/** Camera pitch (deg) that maps to the aim offset's full up / down pose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aim", meta = (Units = "deg", ClampMin = "10"))
	float AimPitchRange = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aim", meta = (ClampMin = "1"))
	float CrosshairSize = 6.f;

	/** How fast the camera eases in and out of the aim view (higher = snappier). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aim")
	float AimBlendSpeed = 12.f;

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
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);

	void BindInput(APlayerController* PC);
	void UnbindInput();
	void FinishReload();
	FVector GetMuzzleLocation() const;
	void ShowCrosshair(bool bShow);

	/** shortcut: raw Slate dot on the game viewport; replace with the HUD widget when UI is designed. */
	TSharedPtr<class SWidget> Crosshair;
	TSharedPtr<struct FSlateBrush> CrosshairBrush;

	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> WeaponInput;

	TWeakObjectPtr<APlayerController> BoundController;
	FTimerHandle ReloadTimer;
	double LastFireTime = -1000.0;
	bool bReloading = false;

	// Aim stance: hip values captured at BeginPlay, blended by AimAlpha (0 = hip, 1 = aim).
	TWeakObjectPtr<USpringArmComponent> Boom;
	TWeakObjectPtr<UCameraComponent> Camera;
	float HipArmLength = 0.f;
	FVector HipSocketOffset = FVector::ZeroVector;
	float HipFieldOfView = 90.f;
	float HipWalkSpeed = 0.f;
	bool bHipOrientToMovement = true;
	bool bHipUseControllerDesiredRotation = false;
	float AimAlpha = 0.f;
	bool bAiming = false;
};
