#include "KC/KCManeuverComponent.h"

#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "KC/KCAnimVars.h"
#include "KC/KCRevolverComponent.h"
#include "KC/KCShipPawn.h"
#include "KC/KCTrafficDirector.h"

UKCManeuverComponent::UKCManeuverComponent()
{
	// Ticks to mirror the crouch state (which lands a frame after the request) into the anim BP.
	PrimaryComponentTick.bCanEverTick = true;
}

float UKCManeuverComponent::ComputeWalkSpeed(float BaseSpeed, bool bSprinting, bool bAiming, float SprintMultiplier, float AimScale)
{
	// Aiming wins over sprinting: you can't sprint with the gun up.
	if (bAiming)
	{
		return BaseSpeed * AimScale;
	}
	return bSprinting ? BaseSpeed * SprintMultiplier : BaseSpeed;
}

ACharacter* UKCManeuverComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

bool UKCManeuverComponent::IsCrouched() const
{
	const ACharacter* Character = GetCharacter();
	return Character && Character->bIsCrouched;
}

void UKCManeuverComponent::BeginPlay()
{
	Super::BeginPlay();

	if (ACharacter* Character = GetCharacter())
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			BaseWalkSpeed = Movement->MaxWalkSpeed;
			if (const USceneComponent* Mesh = Character->GetMesh())
			{
				MeshRest = Mesh->GetRelativeTransform();
			}
			Movement->GetNavAgentPropertiesRef().bCanCrouch = true;
			Movement->MaxWalkSpeedCrouched = CrouchWalkSpeed;
		}
	}

	// Runtime input so the component works on any character Blueprint without extra assets.
	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Maneuver"));
	auto MakeAction = [this](const TCHAR* Name)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = EInputActionValueType::Boolean;
		return Action;
	};
	SprintAction = MakeAction(TEXT("IA_Sprint"));
	CrouchAction = MakeAction(TEXT("IA_Crouch"));
	InteractAction = MakeAction(TEXT("IA_Interact"));
	JetpackAction = MakeAction(TEXT("IA_Jetpack"));
	MappingContext->MapKey(SprintAction, SprintKey);
	MappingContext->MapKey(SprintAction, SprintGamepadKey);
	MappingContext->MapKey(CrouchAction, CrouchKey);
	MappingContext->MapKey(CrouchAction, CrouchGamepadKey);
	MappingContext->MapKey(InteractAction, InteractKey);
	MappingContext->MapKey(InteractAction, InteractGamepadKey);
	MappingContext->MapKey(JetpackAction, JetpackKey);
	MappingContext->MapKey(JetpackAction, JetpackGamepadKey);

	if (APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		Pawn->ReceiveControllerChangedDelegate.AddDynamic(this, &UKCManeuverComponent::HandleControllerChanged);
		BindInput(Cast<APlayerController>(Pawn->GetController()));
	}
}

void UKCManeuverComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindInput();
	Super::EndPlay(EndPlayReason);
}

void UKCManeuverComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const bool bCrouched = IsCrouched();
	if (bCrouched != bWasCrouched)
	{
		bWasCrouched = bCrouched;
		KCAnimVars::SetBool(GetOwner(), TEXT("IsCrouching"), bCrouched);
		RefreshSpeed();
	}

	ACharacter* Character = GetCharacter();
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return;
	}
	// Fly mode starts with sprint in the air. Flying mode has no gravity and keeps the anim BP on its standing / moving
	// states instead of the fall pose; flight ends on crouch (engines cut) or when leaving the body.
	const bool bBoosting = IsJetBoosting();
	if (bBoosting && !bFlying)
	{
		EnterFlight();
	}
	if (Movement->IsMovingOnGround())
	{
		BurstsUsed = 0;
	}
	// Free fall: once falling fast, a belly-down skydive with full air control; forward input dives head first.
	const bool bFreeFall = !bFlying && Movement->IsFalling() && Movement->Velocity.Z < -SkydiveStartSpeed;
	if (bFreeFall != bSkydiving)
	{
		bSkydiving = bFreeFall;
		if (bSkydiving)
		{
			SavedAirControl = Movement->AirControl;
			Movement->AirControl = SkydiveAirControl;
		}
		else
		{
			Movement->AirControl = SavedAirControl;
			RefreshSpeed();
		}
	}
	// Dive on forward input relative to the camera (W), not the body, which turns to face any input.
	const FVector CameraForward = FRotator(0.f, Character->GetControlRotation().Yaw, 0.f).Vector();
	bDiving = bSkydiving && FVector::DotProduct(Movement->GetCurrentAcceleration().GetSafeNormal2D(), CameraForward) > 0.7f;
	if (bSkydiving)
	{
		// The in-air speed limit is the walk speed; lift it so steering and the dive glide aren't pulled back.
		Movement->MaxWalkSpeed = bDiving ? DiveGlideSpeed : SkydiveSteerSpeed;
		Movement->Velocity = StepSkydive(Movement->Velocity, CameraForward, bDiving, SkydiveTerminalSpeed, DiveTerminalSpeed,
			DiveGlideSpeed, DiveGlideAcceleration, DeltaTime);
	}
	if (bFlying)
	{
		if (!Movement->IsFlying())
		{
			Movement->SetMovementMode(MOVE_Flying);
		}
		if (bBoosting)
		{
			// Fly where the camera looks, nose first; this owns the whole velocity.
			const FRotator View = Character->GetControlRotation();
			Movement->Velocity = StepJetBoost(Movement->Velocity, View.Vector(), JetBoostSpeed, JetBoostAcceleration, DeltaTime);
			Character->SetActorRotation(FRotator(0.f, View.Yaw, 0.f));
		}
		else
		{
			// Climb while thrusting, otherwise hold altitude like a flying car; WASD drives the rest.
			Movement->Velocity.Z = StepJetpackZ(Movement->Velocity.Z, bJetting ? JetpackClimbSpeed : 0.f, JetpackAcceleration, DeltaTime);
		}
	}
	UpdateLean(DeltaTime);
}

FVector UKCManeuverComponent::StepSkydive(const FVector& Velocity, const FVector& Forward, bool bDive, float BellyTerminal, float DiveTerminal,
	float GlideSpeed, float GlideAcceleration, float DeltaTime)
{
	FVector Out = Velocity;
	// Drag: no faster than terminal speed for the pose.
	Out.Z = FMath::Max(Out.Z, -(bDive ? DiveTerminal : BellyTerminal));
	if (bDive)
	{
		const FVector2D Glide = FMath::Vector2DInterpConstantTo(FVector2D(Out), FVector2D(Forward.GetSafeNormal2D()) * GlideSpeed, DeltaTime, GlideAcceleration);
		Out.X = Glide.X;
		Out.Y = Glide.Y;
	}
	return Out;
}

FVector2D UKCManeuverComponent::FlightLean(float HorizontalSpeed, float YawRate, float FullLeanSpeed, float MaxLean, float MaxBank)
{
	const float Pitch = MaxLean * FMath::Clamp(HorizontalSpeed / FMath::Max(FullLeanSpeed, 1.f), 0.f, 1.f);
	// Turning right (yaw rising) banks right (roll positive), like a car on rails or a jet.
	const float Bank = FMath::Clamp(YawRate * 0.25f, -MaxBank, MaxBank);
	return FVector2D(Pitch, Bank);
}

void UKCManeuverComponent::UpdateLean(float DeltaTime)
{
	ACharacter* Character = GetCharacter();
	USceneComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	if (!Mesh || DeltaTime <= 0.f)
	{
		return;
	}
	const float Yaw = Character->GetActorRotation().Yaw;
	const float YawRate = FMath::FindDeltaAngleDegrees(LastYaw, Yaw) / DeltaTime;
	LastYaw = Yaw;
	const FVector2D Target = bFlying ? FlightLean(FVector2D(Character->GetVelocity()).Size(), YawRate, JetBoostSpeed, MaxFlightLean, MaxFlightBank)
		: bSkydiving ? FVector2D(bDiving ? DiveLean : SkydiveLean, FMath::Clamp(YawRate * 0.25f, -MaxFlightBank, MaxFlightBank))
		: FVector2D::ZeroVector;
	const FVector2D Previous = Lean;
	Lean = FMath::Vector2DInterpTo(Lean, Target, DeltaTime, 4.f);
	if (Lean.IsNearlyZero(0.01f))
	{
		Lean = FVector2D::ZeroVector;
		if (!Previous.IsZero())
		{
			Mesh->SetRelativeTransform(MeshRest);
		}
		return;
	}
	// Tilt the body about the capsule's centre: head forward when leaning, rolled into turns. Only the visible mesh
	// tilts; the capsule and camera stay upright.
	const FQuat Tilt = FRotator(-Lean.X, 0.f, Lean.Y).Quaternion();
	Mesh->SetRelativeLocationAndRotation(Tilt.RotateVector(MeshRest.GetLocation()), Tilt * MeshRest.GetRotation());
}

void UKCManeuverComponent::EnterFlight()
{
	ACharacter* Character = GetCharacter();
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (bFlying || !Movement)
	{
		return;
	}
	bFlying = true;
	if (Character->bIsCrouched)
	{
		Character->UnCrouch();
	}
	SavedMaxFlySpeed = Movement->MaxFlySpeed;
	SavedBrakingFlying = Movement->BrakingDecelerationFlying;
	SavedMaxAcceleration = Movement->MaxAcceleration;
	Movement->MaxFlySpeed = FlightCruiseSpeed;
	Movement->BrakingDecelerationFlying = FlightBraking;
	Movement->MaxAcceleration = FlightAcceleration;
	Movement->SetMovementMode(MOVE_Flying);
}

void UKCManeuverComponent::ExitFlight()
{
	ACharacter* Character = GetCharacter();
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!bFlying || !Movement)
	{
		return;
	}
	bFlying = false;
	Movement->MaxFlySpeed = SavedMaxFlySpeed;
	Movement->BrakingDecelerationFlying = SavedBrakingFlying;
	Movement->MaxAcceleration = SavedMaxAcceleration;
	if (Movement->IsFlying())
	{
		Movement->SetMovementMode(MOVE_Falling);
	}
}

FVector UKCManeuverComponent::StepJetBoost(const FVector& Velocity, const FVector& Aim, float Speed, float Acceleration, float DeltaTime)
{
	return FMath::VInterpConstantTo(Velocity, Aim.GetSafeNormal() * Speed, DeltaTime, Acceleration);
}

bool UKCManeuverComponent::IsJetBoosting() const
{
	const ACharacter* Character = GetCharacter();
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	return bWantsSprint && Movement && (Movement->IsFalling() || Movement->IsFlying());
}

float UKCManeuverComponent::StepJetpackZ(float VelocityZ, float ClimbSpeed, float Acceleration, float DeltaTime)
{
	return FMath::FInterpConstantTo(VelocityZ, ClimbSpeed, DeltaTime, Acceleration);
}

void UKCManeuverComponent::StartJetpack()
{
	bJetting = true;
	ACharacter* Character = GetCharacter();
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	// In the air (not flying): a burst up, like a double jump. On the ground Space is the normal jump.
	if (Movement && Movement->IsFalling() && !bFlying && BurstsUsed < JetpackBursts)
	{
		++BurstsUsed;
		Character->LaunchCharacter(FVector(0.f, 0.f, JetpackBurstSpeed), false, true);
	}
}

void UKCManeuverComponent::StopJetpack()
{
	bJetting = false;
}

void UKCManeuverComponent::HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
	UnbindInput();
	BindInput(Cast<APlayerController>(NewController));
}

void UKCManeuverComponent::BindInput(APlayerController* PC)
{
	if (!PC || !PC->IsLocalController() || BoundController.Get() == PC)
	{
		return;
	}
	if (ULocalPlayer* LocalPlayer = PC->GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Subsystem->AddMappingContext(MappingContext, 1);
		}
	}
	ManeuverInput = NewObject<UEnhancedInputComponent>(GetOwner(), TEXT("ManeuverInput"));
	ManeuverInput->RegisterComponent();
	ManeuverInput->BindAction(SprintAction, ETriggerEvent::Started, this, &UKCManeuverComponent::StartSprint);
	ManeuverInput->BindAction(SprintAction, ETriggerEvent::Completed, this, &UKCManeuverComponent::StopSprint);
	ManeuverInput->BindAction(CrouchAction, ETriggerEvent::Started, this, &UKCManeuverComponent::ToggleCrouch);
	ManeuverInput->BindAction(InteractAction, ETriggerEvent::Started, this, &UKCManeuverComponent::Interact);
	ManeuverInput->BindAction(JetpackAction, ETriggerEvent::Started, this, &UKCManeuverComponent::StartJetpack);
	ManeuverInput->BindAction(JetpackAction, ETriggerEvent::Completed, this, &UKCManeuverComponent::StopJetpack);
	PC->PushInputComponent(ManeuverInput);
	BoundController = PC;
}

void UKCManeuverComponent::UnbindInput()
{
	APlayerController* PC = BoundController.Get();
	if (PC && ManeuverInput)
	{
		PC->PopInputComponent(ManeuverInput);
		if (ULocalPlayer* LocalPlayer = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				Subsystem->RemoveMappingContext(MappingContext);
			}
		}
	}
	if (ManeuverInput)
	{
		ManeuverInput->DestroyComponent();
		ManeuverInput = nullptr;
	}
	BoundController.Reset();
	// Leaving the body (e.g. boarding a ship) must not leave it stuck sprinting or thrusting.
	bWantsSprint = false;
	StopJetpack();
	ExitFlight();
}

void UKCManeuverComponent::RefreshSpeed()
{
	ACharacter* Character = GetCharacter();
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return;
	}
	const UKCRevolverComponent* Revolver = Character->FindComponentByClass<UKCRevolverComponent>();
	const bool bAiming = Revolver && Revolver->IsAiming();
	const float AimScale = Revolver ? Revolver->AimWalkSpeedScale : 1.f;
	Movement->MaxWalkSpeed = ComputeWalkSpeed(BaseWalkSpeed, IsSprinting(), bAiming, SprintSpeedMultiplier, AimScale);
}

void UKCManeuverComponent::ToggleCrouch()
{
	ACharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}
	// In the air, crouch cuts the engines: drop and land.
	if (bFlying)
	{
		ExitFlight();
		return;
	}
	if (Character->bIsCrouched)
	{
		Character->UnCrouch();
	}
	else
	{
		bWantsSprint = false;
		Character->Crouch();
	}
}

bool UKCManeuverComponent::TryBoardShip()
{
	ACharacter* Character = GetCharacter();
	if (!Character || !GetWorld())
	{
		return false;
	}
	// A pilot seat within reach, or the hull of a seatless vehicle already taken out of traffic.
	const FVector From = Character->GetActorLocation();
	for (TActorIterator<AKCShipPawn> It(GetWorld()); It; ++It)
	{
		if (It->CanBeBoarded())
		{
			if (USceneComponent* Seat = It->FindSeatNear(From, BoardRange))
			{
				return It->Board(Character, Seat);
			}
			if (It->IsNearHull(From, VehicleBoardRange))
			{
				return It->Board(Character, nullptr);
			}
		}
	}
	// Otherwise any traffic vehicle (flying past or parked) within reach becomes pilotable.
	for (TActorIterator<AKCTrafficDirector> It(GetWorld()); It; ++It)
	{
		if (AActor* Vehicle = It->FindVehicleNear(From, VehicleBoardRange))
		{
			AKCShipPawn* Shell = It->MakePilotable(Vehicle);
			return Shell && Shell->Board(Character, nullptr);
		}
	}
	return false;
}
