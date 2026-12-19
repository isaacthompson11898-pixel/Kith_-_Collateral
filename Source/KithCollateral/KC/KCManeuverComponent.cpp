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
	MappingContext->MapKey(SprintAction, SprintKey);
	MappingContext->MapKey(SprintAction, SprintGamepadKey);
	MappingContext->MapKey(CrouchAction, CrouchKey);
	MappingContext->MapKey(CrouchAction, CrouchGamepadKey);
	MappingContext->MapKey(InteractAction, InteractKey);
	MappingContext->MapKey(InteractAction, InteractGamepadKey);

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
	// Leaving the body (e.g. boarding a ship) must not leave it stuck sprinting.
	bWantsSprint = false;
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
	const FVector From = Character->GetActorLocation();
	AKCShipPawn* Best = nullptr;
	float BestDistance = BoardRange;
	for (TActorIterator<AKCShipPawn> It(GetWorld()); It; ++It)
	{
		// Distance to the ship's bounding box, so big ships can be boarded from their sides.
		FVector Origin, Extent;
		It->GetActorBounds(true, Origin, Extent);
		const float Distance = FMath::Sqrt(FBox(Origin - Extent, Origin + Extent).ComputeSquaredDistanceToPoint(From));
		if (Distance <= BestDistance && It->CanBeBoarded())
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return Best && Best->Board(Character);
}
