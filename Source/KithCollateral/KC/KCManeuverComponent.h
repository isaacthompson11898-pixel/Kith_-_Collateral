#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InputCoreTypes.h"
#include "KCManeuverComponent.generated.h"

class UInputAction;
class UInputMappingContext;
class UEnhancedInputComponent;
class ACharacter;

/**
 * On-foot maneuvering for the player character: hold to sprint, toggle crouch, and board a nearby ship.
 * Owns the character's walk speed so sprint, crouch and the revolver's aim slow-down combine in one place.
 * shortcut: keys are FKey settings and input actions are built at runtime; move to input assets when controls are designed.
 */
UCLASS(ClassGroup = (KithCollateral), meta = (BlueprintSpawnableComponent))
class KITHCOLLATERAL_API UKCManeuverComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UKCManeuverComponent();

	/** Walk speed for the given state. Pure so it can be tested without a world. */
	static float ComputeWalkSpeed(float BaseSpeed, bool bSprinting, bool bAiming, float SprintMultiplier, float AimScale);

	/** Re-applies the walk speed from the current sprint/aim state. */
	UFUNCTION(BlueprintCallable, Category = "Maneuver")
	void RefreshSpeed();

	UFUNCTION(BlueprintCallable, Category = "Maneuver")
	void ToggleCrouch();

	/** Takes the controls if a ship's pilot seat is within BoardRange. */
	UFUNCTION(BlueprintCallable, Category = "Maneuver")
	bool TryBoardShip();

	UFUNCTION(BlueprintPure, Category = "Maneuver")
	bool IsSprinting() const { return bWantsSprint && !IsCrouched(); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Tuning", meta = (ClampMin = "1.0"))
	float SprintSpeedMultiplier = 1.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Tuning", meta = (Units = "cm/s"))
	float CrouchWalkSpeed = 200.f;

	/** How close to a ship's pilot seat the player must be to take the controls. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Tuning", meta = (Units = "cm"))
	float BoardRange = 200.f;

	/** How close to a seatless vehicle's hull (flying car, small ship) the player must be to take it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Tuning", meta = (Units = "cm"))
	float VehicleBoardRange = 300.f;

	UPROPERTY(EditAnywhere, Category = "Maneuver|Keys")
	FKey SprintKey = EKeys::LeftShift;

	UPROPERTY(EditAnywhere, Category = "Maneuver|Keys")
	FKey SprintGamepadKey = EKeys::Gamepad_LeftThumbstick;

	UPROPERTY(EditAnywhere, Category = "Maneuver|Keys")
	FKey CrouchKey = EKeys::C;

	UPROPERTY(EditAnywhere, Category = "Maneuver|Keys")
	FKey CrouchGamepadKey = EKeys::Gamepad_FaceButton_Right;

	UPROPERTY(EditAnywhere, Category = "Maneuver|Keys")
	FKey InteractKey = EKeys::F;

	UPROPERTY(EditAnywhere, Category = "Maneuver|Keys")
	FKey InteractGamepadKey = EKeys::Gamepad_FaceButton_Top;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);

	void BindInput(APlayerController* PC);
	void UnbindInput();
	void StartSprint() { bWantsSprint = true; RefreshSpeed(); }
	void StopSprint() { bWantsSprint = false; RefreshSpeed(); }
	void Interact() { TryBoardShip(); }
	bool IsCrouched() const;
	ACharacter* GetCharacter() const;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> ManeuverInput;

	TWeakObjectPtr<APlayerController> BoundController;
	float BaseWalkSpeed = 0.f;
	bool bWantsSprint = false;
	bool bWasCrouched = false;
};
