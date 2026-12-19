#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "KCShipPawn.generated.h"

class UBoxComponent;
class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;
class ACharacter;

/**
 * Pilotable ship. Reparent a ship Blueprint to this class: its meshes ride on ShipRoot, a collision box is
 * fitted to their bounds at BeginPlay, and the player boards/leaves with the interact key.
 * Flight is arcade hover: thrust/strafe/lift with drag and a speed cap, mouse turns and pitches, Q/E roll; no gravity.
 * shortcut: keys are FKey settings and input actions are built at runtime; move to input assets when controls are designed.
 */
UCLASS()
class KITHCOLLATERAL_API AKCShipPawn : public APawn
{
	GENERATED_BODY()

public:
	AKCShipPawn();

	/** One integration step of the flight model: accelerate, apply drag, clamp speed. Pure so it can be tested. */
	static FVector StepVelocity(const FVector& Velocity, const FVector& Acceleration, float Drag, float MaxSpeed, float DeltaTime);

	/** Puts the character's controller in the pilot seat. The character rides along hidden. */
	UFUNCTION(BlueprintCallable, Category = "Ship")
	bool Board(ACharacter* NewPilot);

	/** Returns the pilot to their body beside the ship. */
	UFUNCTION(BlueprintCallable, Category = "Ship")
	void Disembark();

	UFUNCTION(BlueprintPure, Category = "Ship")
	bool CanBeBoarded() const { return !Pilot.IsValid() && !IsSeatChangeCoolingDown(); }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USceneComponent> ShipRoot;

	/** Fitted to the ship's meshes at BeginPlay; used for sweeping movement. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UBoxComponent> CollisionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UCameraComponent> Camera;

	/** Yaw of the model's nose relative to the actor's X axis (90 = nose along +Y). Thrust, turning and the camera follow the nose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight", meta = (Units = "deg"))
	float NoseYaw = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight", meta = (Units = "cm/s"))
	float MaxSpeed = 9000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight")
	float Acceleration = 10000.f;

	/** Velocity bleed per second (higher = stops faster when you let go). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight")
	float Drag = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight", meta = (ClampMin = "1.0"))
	float BoostMultiplier = 2.5f;

	/** Degrees of turn per unit of mouse/stick input per frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight")
	float LookSensitivity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight", meta = (Units = "deg/s"))
	float RollRate = 90.f;

	/** Eases roll back to level when no roll input is held (keeps city flying readable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight")
	bool bAutoLevelRoll = true;

	/** Where the pilot is placed on leaving, in ship space; zero = beside the collision box on the right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship")
	FVector ExitOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Ship|Keys") FKey ForwardKey = EKeys::W;
	UPROPERTY(EditAnywhere, Category = "Ship|Keys") FKey BackKey = EKeys::S;
	UPROPERTY(EditAnywhere, Category = "Ship|Keys") FKey RightKey = EKeys::D;
	UPROPERTY(EditAnywhere, Category = "Ship|Keys") FKey LeftKey = EKeys::A;
	UPROPERTY(EditAnywhere, Category = "Ship|Keys") FKey UpKey = EKeys::SpaceBar;
	UPROPERTY(EditAnywhere, Category = "Ship|Keys") FKey DownKey = EKeys::LeftControl;
	UPROPERTY(EditAnywhere, Category = "Ship|Keys") FKey RollRightKey = EKeys::E;
	UPROPERTY(EditAnywhere, Category = "Ship|Keys") FKey RollLeftKey = EKeys::Q;
	UPROPERTY(EditAnywhere, Category = "Ship|Keys") FKey BoostKey = EKeys::LeftShift;
	UPROPERTY(EditAnywhere, Category = "Ship|Keys") FKey ExitKey = EKeys::F;
	UPROPERTY(EditAnywhere, Category = "Ship|Keys") FKey ExitGamepadKey = EKeys::Gamepad_FaceButton_Top;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;

private:
	void BuildInput();
	void FitCollisionToMeshes();
	void SetThrust(const FInputActionValue& Value) { ThrustInput = Value.Get<float>(); }
	void SetStrafe(const FInputActionValue& Value) { StrafeInput = Value.Get<float>(); }
	void SetLift(const FInputActionValue& Value) { LiftInput = Value.Get<float>(); }
	void SetRoll(const FInputActionValue& Value) { RollInput = Value.Get<float>(); }
	void AddLook(const FInputActionValue& Value) { LookInput += Value.Get<FVector2D>(); }
	void StartBoost() { bBoosting = true; }
	void StopBoost() { bBoosting = false; }

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ThrustAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> StrafeAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LiftAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RollAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> BoostAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ExitAction;

	/** Board and leave share a key; ignore a second change while that key is still held. */
	bool IsSeatChangeCoolingDown() const;

	TWeakObjectPtr<ACharacter> Pilot;
	double LastSeatChangeTime = -1000.0;
	FVector Velocity = FVector::ZeroVector;
	FVector2D LookInput = FVector2D::ZeroVector;
	float ThrustInput = 0.f;
	float StrafeInput = 0.f;
	float LiftInput = 0.f;
	float RollInput = 0.f;
	bool bBoosting = false;
};
