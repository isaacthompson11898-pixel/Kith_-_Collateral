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

	/** Vertical speed after one jetpack step: eases towards ClimbSpeed at Acceleration. Pure so it can be tested. */
	static float StepJetpackZ(float VelocityZ, float ClimbSpeed, float Acceleration, float DeltaTime);

	/** Lean of the flying body: X = pitch forward, Y = bank (degrees). Upright when hovering, nearly flat at boost
	 *  speed (Iron Man), banked into turns. Pure so it can be tested. */
	static FVector2D FlightLean(float HorizontalSpeed, float YawRate, float FullLeanSpeed, float MaxLean, float MaxBank);

	/** Free fall step: caps the fall at the belly (or dive) terminal speed and, diving, glides towards Forward * GlideSpeed. Pure so it can be tested. */
	static FVector StepSkydive(const FVector& Velocity, const FVector& Forward, bool bDive, float BellyTerminal, float DiveTerminal,
		float GlideSpeed, float GlideAcceleration, float DeltaTime);

	/** Jetpack (pressed): in the air, a burst upward to clear an obstacle, like a double jump (JetpackBursts per airtime).
	 *  In fly mode, held, it climbs. */
	UFUNCTION(BlueprintCallable, Category = "Maneuver")
	void StartJetpack();

	UFUNCTION(BlueprintCallable, Category = "Maneuver")
	void StopJetpack();

	UFUNCTION(BlueprintPure, Category = "Maneuver")
	bool IsJetpacking() const { return bJetting; }

	/** Flight mode: hovers like a flying car, WASD cruises, Space climbs, sprint boosts; crouch in the air cuts the engines. */
	UFUNCTION(BlueprintPure, Category = "Maneuver")
	bool IsFlying() const { return bFlying; }

	UFUNCTION(BlueprintCallable, Category = "Maneuver")
	void ExitFlight();

	/** Velocity after one jet-boost step: eases towards Aim * Speed at Acceleration (gravity is ignored while boosting). Pure so it can be tested. */
	static FVector StepJetBoost(const FVector& Velocity, const FVector& Aim, float Speed, float Acceleration, float DeltaTime);

	/** Jet boost: sprint held while airborne flies the character where the camera looks, like a jet. */
	UFUNCTION(BlueprintPure, Category = "Maneuver")
	bool IsJetBoosting() const;

	/** shortcut: endless fuel, no VFX/sound; add a fuel tank (like the ship's boost) and thruster FX when the jetpack is designed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Jetpack", meta = (Units = "cm/s"))
	float JetpackClimbSpeed = 1200.f;

	/** Must beat gravity (about 1700 cm/s² on the template character) to climb from a fall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Jetpack", meta = (ClampMin = "0"))
	float JetpackAcceleration = 4000.f;

	/** Jetpack burst: upward speed it gives, and how many per jump (refilled on landing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Jetpack", meta = (Units = "cm/s"))
	float JetpackBurstSpeed = 1400.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Jetpack", meta = (ClampMin = "0"))
	int32 JetpackBursts = 2;

	/** Free fall: falling faster than this turns into a belly-down skydive with full air control. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Skydive", meta = (Units = "cm/s"))
	float SkydiveStartSpeed = 1500.f;

	/** Belly-down fall speed: floatier than a dive. The engine's default physics volume caps any fall at 4000 cm/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Skydive", meta = (Units = "cm/s"))
	float SkydiveTerminalSpeed = 3000.f;

	/** How fast you can steer sideways belly-down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Skydive", meta = (Units = "cm/s"))
	float SkydiveSteerSpeed = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Skydive", meta = (ClampMin = "0", ClampMax = "1"))
	float SkydiveAirControl = 1.f;

	/** Head dive (forward held while skydiving): faster fall and a forward glide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Skydive", meta = (Units = "cm/s"))
	float DiveTerminalSpeed = 4000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Skydive", meta = (Units = "cm/s"))
	float DiveGlideSpeed = 2500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Skydive", meta = (ClampMin = "0"))
	float DiveGlideAcceleration = 1500.f;

	/** Body pitch: belly down when skydiving, head down when diving (degrees forward from upright). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Skydive", meta = (Units = "deg"))
	float SkydiveLean = 85.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Skydive", meta = (Units = "deg"))
	float DiveLean = 140.f;

	/** Flying-car handling: WASD cruise speed, how fast it gets there, and how gently it glides to a stop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Jetpack", meta = (Units = "cm/s"))
	float FlightCruiseSpeed = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Jetpack", meta = (ClampMin = "0"))
	float FlightAcceleration = 2500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Jetpack", meta = (ClampMin = "0"))
	float FlightBraking = 600.f;

	/** Body lean when flying: forward at full boost speed, and the most it banks into a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Jetpack", meta = (Units = "deg"))
	float MaxFlightLean = 85.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Jetpack", meta = (Units = "deg"))
	float MaxFlightBank = 35.f;

	/** shortcut: no fuel, flying pose is the standing anim tilted, no FX; add a fuel tank, a proper flight pose and contrails when the jetpack is designed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Jetpack", meta = (Units = "cm/s"))
	float JetBoostSpeed = 4500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maneuver|Jetpack", meta = (ClampMin = "0"))
	float JetBoostAcceleration = 6000.f;

	/** Held, like jump (Space still jumps from the ground; holding it keeps climbing). */
	UPROPERTY(EditAnywhere, Category = "Maneuver|Keys")
	FKey JetpackKey = EKeys::SpaceBar;

	UPROPERTY(EditAnywhere, Category = "Maneuver|Keys")
	FKey JetpackGamepadKey = EKeys::Gamepad_FaceButton_Bottom;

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
	TObjectPtr<UInputAction> JetpackAction;

	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> ManeuverInput;

	TWeakObjectPtr<APlayerController> BoundController;
	float BaseWalkSpeed = 0.f;
	bool bWantsSprint = false;
	bool bWasCrouched = false;
	bool bJetting = false;
	bool bFlying = false;
	int32 BurstsUsed = 0;
	// Free fall state, and the air control outside it.
	bool bSkydiving = false;
	bool bDiving = false;
	float SavedAirControl = 0.f;
	// Movement settings outside flight, restored on landing.
	float SavedMaxFlySpeed = 0.f;
	float SavedBrakingFlying = 0.f;
	float SavedMaxAcceleration = 0.f;
	// Body lean (pitch, bank) and the mesh's resting place it tilts from.
	FVector2D Lean = FVector2D::ZeroVector;
	FTransform MeshRest;
	float LastYaw = 0.f;
	void EnterFlight();
	void UpdateLean(float DeltaTime);
};
