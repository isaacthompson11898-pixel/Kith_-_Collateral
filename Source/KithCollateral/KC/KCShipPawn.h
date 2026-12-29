#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "KCShipPawn.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;
class ACharacter;

/** Limited boost: drains while used, refills while not; once emptied it stays locked until full again. */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCBoostTank
{
	GENERATED_BODY()

	/** Seconds of boost when full. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boost", meta = (ClampMin = "0.1", Units = "s"))
	float Capacity = 3.f;

	/** Seconds to refill from empty to full. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boost", meta = (ClampMin = "0.1", Units = "s"))
	float RefillSeconds = 3.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boost")
	float Charge = 3.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boost")
	bool bLockedOut = false;

	/** Advances the tank one frame; returns whether boost is active this frame. */
	bool Update(bool bWantBoost, float DeltaTime)
	{
		const bool bActive = bWantBoost && !bLockedOut && Charge > 0.f;
		if (bActive)
		{
			Charge = FMath::Max(0.f, Charge - DeltaTime);
			bLockedOut = Charge <= 0.f;
		}
		else
		{
			Charge = FMath::Min(Capacity, Charge + Capacity / RefillSeconds * DeltaTime);
			if (Charge >= Capacity)
			{
				bLockedOut = false;
			}
		}
		return bActive;
	}
};

/**
 * Pilotable ship. Reparent a ship Blueprint to this class: its meshes ride on ShipRoot, and one oriented collision box
 * per major part is fitted at BeginPlay and swept as the ship moves. Never streamed out by World Partition.
 * The player takes the controls at a pilot seat (components tagged PilotSeatTag) and leaves back to that seat with the same key.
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

	/** New throttle after one scroll step, clamped to [1, MaxThrottle]. Pure so it can be tested. */
	static float StepThrottle(float Throttle, float ScrollDelta, float Step, float MaxThrottle);

	/** Nearest pilot seat within MaxDistance of Location, or null. */
	UFUNCTION(BlueprintCallable, Category = "Ship")
	USceneComponent* FindSeatNear(const FVector& Location, float MaxDistance) const;

	/** Sits the character in Seat and gives their controller the ship. The character rides along hidden. */
	UFUNCTION(BlueprintCallable, Category = "Ship")
	bool Board(ACharacter* NewPilot, USceneComponent* Seat);

	/** Stands the pilot up beside their seat and returns control of their body. The ship stops and hovers. */
	UFUNCTION(BlueprintCallable, Category = "Ship")
	void Disembark();

	UFUNCTION(BlueprintPure, Category = "Ship")
	bool CanBeBoarded() const { return !Pilot.IsValid() && !IsSeatChangeCoolingDown(); }

	/** True when Location is within Range of the hull (only for ships boardable from anywhere). */
	UFUNCTION(BlueprintPure, Category = "Ship")
	bool IsNearHull(const FVector& Location, float Range) const;

	/** Re-fits the hull boxes (and, with bCameraFromSize, the chase camera) to the meshes on the ship and any actors attached to it. */
	UFUNCTION(BlueprintCallable, Category = "Ship")
	void RefitHull();

	/** For vehicles without seats: board from anywhere near the hull; leaving stands the pilot on the roof. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship")
	bool bBoardAnywhere = false;

	/** Sets the chase camera's distance and height from the hull size (small vehicles get a closer camera). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship")
	bool bCameraFromSize = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USceneComponent> ShipRoot;

	/** Most hull boxes swept per frame (largest parts first). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Collision", meta = (ClampMin = "1", ClampMax = "64"))
	int32 MaxHullParts = 24;

	/** Parts smaller than this (largest half-size) don't get a hull box; they sit inside bigger parts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Collision", meta = (Units = "cm"))
	float MinHullPartSize = 150.f;

	/** Draws the hull boxes in play (development builds), to check the fit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Collision")
	bool bDrawHull = false;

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

	/** Highest throttle the scroll wheel reaches, as a multiple of MaxSpeed (1 = base). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight", meta = (ClampMin = "1.0"))
	float MaxThrottle = 3.f;

	/** Throttle change per scroll notch (0.1 = 10%). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight", meta = (ClampMin = "0.01"))
	float ThrottleStep = 0.1f;

	/** Boost multiplies the current throttle's speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight", meta = (ClampMin = "1.0"))
	float BoostMultiplier = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight")
	FKCBoostTank BoostTank;

	/** Components with this tag are pilot seats (on the ship or its child actors). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship")
	FName PilotSeatTag = TEXT("PilotSeat");

	/**
	 * World Partition loading range (cm) forced for every grid while this ship is in play, so the world doesn't
	 * unload around a fast-flying ship. 0 = leave the level's own range.
	 * shortcut: per-ship runtime override; move to level/grid settings and HLODs when real levels are built.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship", meta = (Units = "cm"))
	float StreamingRangeOverride = 1000000.f;

	/** Shows throttle, speed, boost and what the ship bumped into (development builds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship")
	bool bShowFlightReadout = true;

	/** Degrees of turn per unit of mouse/stick input per frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight")
	float LookSensitivity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight", meta = (Units = "deg/s"))
	float RollRate = 90.f;

	/** Eases roll back to level when no roll input is held (keeps city flying readable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Flight")
	bool bAutoLevelRoll = true;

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
	/** Builds one oriented box per major mesh part, in actor space. */
	void FitHullParts();
	/** Sweeps every hull box by Move; returns the earliest blocking hit, if any. */
	bool SweepHull(const FVector& Move, FHitResult& OutHit) const;

	struct FHullPart
	{
		FTransform Local;   // box centre + rotation relative to the actor
		FVector Extent;     // half-size, already scaled
	};
	TArray<FHullPart> HullParts;
	FBox HullBoundsLocal = FBox(ForceInit);
	void SetThrust(const FInputActionValue& Value) { ThrustInput = Value.Get<float>(); }
	void SetStrafe(const FInputActionValue& Value) { StrafeInput = Value.Get<float>(); }
	void SetLift(const FInputActionValue& Value) { LiftInput = Value.Get<float>(); }
	void SetRoll(const FInputActionValue& Value) { RollInput = Value.Get<float>(); }
	void AddLook(const FInputActionValue& Value) { LookInput += Value.Get<FVector2D>(); }
	void StartBoost() { bBoosting = true; }
	void StopBoost() { bBoosting = false; }
	void ScrollThrottle(const FInputActionValue& Value) { Throttle = StepThrottle(Throttle, Value.Get<float>(), ThrottleStep, MaxThrottle); }
	void ShowReadout(bool bBoostActive, const AActor* BlockedBy) const;

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ThrustAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> StrafeAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LiftAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RollAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> BoostAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ExitAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ThrottleAction;

	/** Board and leave share a key; ignore a second change while that key is still held. */
	bool IsSeatChangeCoolingDown() const;

	TWeakObjectPtr<ACharacter> Pilot;
	TWeakObjectPtr<USceneComponent> PilotSeat;
	double LastSeatChangeTime = -1000.0;
	float Throttle = 1.f;
	FVector Velocity = FVector::ZeroVector;
	FVector2D LookInput = FVector2D::ZeroVector;
	float ThrustInput = 0.f;
	float StrafeInput = 0.f;
	float LiftInput = 0.f;
	float RollInput = 0.f;
	bool bBoosting = false;
};
