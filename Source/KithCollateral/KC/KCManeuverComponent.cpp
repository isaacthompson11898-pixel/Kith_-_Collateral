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
	// Thrusting flies: no gravity, and the anim BP stands or moves instead of playing the fall pose. Letting go falls again.
	const bool bBoosting = IsJetBoosting();
	const bool bThrusting = bBoosting || bJetting;
	if (bThrusting && !Movement->IsFlying())
	{
		Movement->SetMovementMode(MOVE_Flying);
	}
	else if (!bThrusting && bWasThrusting && Movement->IsFlying())
	{
		Movement->SetMovementMode(MOVE_Falling);
	}
	bWasThrusting = bThrusting;
	if (bBoosting)
	{
		// Fly where the camera looks, nose first; this owns the whole velocity, so gravity has no say.
		const FRotator View = Character->GetControlRotation();
		Movement->Velocity = StepJetBoost(Movement->Velocity, View.Vector(), JetBoostSpeed, JetBoostAcceleration, DeltaTime);
		Character->SetActorRotation(FRotator(0.f, View.Yaw, 0.f));
	}
	else if (bJetting)
	{
		Movement->Velocity.Z = StepJetpackZ(Movement->Velocity.Z, JetpackClimbSpeed, JetpackAcceleration, DeltaTime);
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
	ACharacter* Character = GetCharacter();
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (bJetting || !Movement)
	{
		return;
	}
	bJetting = true;
	SavedAirControl = Movement->AirControl;
	Movement->AirControl = JetpackAirControl;
}

void UKCManeuverComponent::StopJetpack()
{
	ACharacter* Character = GetCharacter();
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!bJetting || !Movement)
	{
		return;
	}
	bJetting = false;
	Movement->AirControl = SavedAirControl;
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
