#include "KC/KCShipPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/ChildActorComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

AKCShipPawn::AKCShipPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	ShipRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ShipRoot"));
	ShipRoot->SetMobility(EComponentMobility::Movable);
	RootComponent = ShipRoot;

	// Only a shape for the movement sweep; it never collides itself.
	CollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("CollisionBox"));
	CollisionBox->SetupAttachment(ShipRoot);
	CollisionBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CollisionBox->SetHiddenInGame(true);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(ShipRoot);
	CameraBoom->TargetArmLength = 6500.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 1500.f);
	CameraBoom->bUsePawnControlRotation = false;
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 4.f;
	CameraBoom->bEnableCameraRotationLag = true;
	CameraBoom->CameraRotationLagSpeed = 5.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom);
}

FVector AKCShipPawn::StepVelocity(const FVector& InVelocity, const FVector& InAcceleration, float InDrag, float InMaxSpeed, float DeltaTime)
{
	const FVector Accelerated = InVelocity + InAcceleration * DeltaTime;
	// Exponential drag: frame-rate independent, coasts to a stop when thrust is released.
	return (Accelerated * FMath::Exp(-InDrag * DeltaTime)).GetClampedToMaxSize(InMaxSpeed);
}

float AKCShipPawn::StepThrottle(float InThrottle, float ScrollDelta, float Step, float InMaxThrottle)
{
	// One notch per event; the wheel's magnitude varies by mouse, so only its direction counts.
	return FMath::Clamp(InThrottle + FMath::Sign(ScrollDelta) * Step, 1.f, InMaxThrottle);
}

USceneComponent* AKCShipPawn::FindSeatNear(const FVector& Location, float MaxDistance) const
{
	USceneComponent* Best = nullptr;
	float BestDistSq = FMath::Square(MaxDistance);
	TArray<USceneComponent*> Parts;
	GetComponents<USceneComponent>(Parts, /*bIncludeFromChildActors=*/true);
	for (USceneComponent* Part : Parts)
	{
		if (Part->ComponentHasTag(PilotSeatTag))
		{
			const float DistSq = FVector::DistSquared(Part->GetComponentLocation(), Location);
			if (DistSq <= BestDistSq)
			{
				Best = Part;
				BestDistSq = DistSq;
			}
		}
	}
	return Best;
}

void AKCShipPawn::BeginPlay()
{
	Super::BeginPlay();

	// Ship kits are usually placed as static set dressing; everything must be movable to fly.
	TArray<USceneComponent*> Parts;
	GetComponents<USceneComponent>(Parts);
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		Parts[i]->SetMobility(EComponentMobility::Movable);
		if (const UChildActorComponent* ChildActor = Cast<UChildActorComponent>(Parts[i]))
		{
			if (AActor* Child = ChildActor->GetChildActor())
			{
				TArray<USceneComponent*> ChildParts;
				Child->GetComponents<USceneComponent>(ChildParts);
				Parts.Append(ChildParts);
			}
		}
	}

	FitCollisionToMeshes();
	BuildInput();
	// Chase camera sits behind the nose, not behind the actor's X axis.
	CameraBoom->SetRelativeRotation(FRotator(0.f, NoseYaw, 0.f));
}

void AKCShipPawn::FitCollisionToMeshes()
{
	// Local-space bounds of every visible part, so any ship Blueprint gets a sensible sweep box.
	const FTransform ToLocal = GetActorTransform().Inverse();
	FBox LocalBounds(ForceInit);
	TArray<UPrimitiveComponent*> Prims;
	GetComponents<UPrimitiveComponent>(Prims, /*bIncludeFromChildActors=*/true);
	for (const UPrimitiveComponent* Prim : Prims)
	{
		if (Prim != CollisionBox && Prim->IsVisible() && Prim->IsRegistered())
		{
			LocalBounds += Prim->Bounds.GetBox().TransformBy(ToLocal);
		}
	}
	if (LocalBounds.IsValid)
	{
		CollisionBox->SetRelativeLocation(LocalBounds.GetCenter());
		CollisionBox->SetBoxExtent(LocalBounds.GetExtent());
	}
}

void AKCShipPawn::BuildInput()
{
	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Ship"));
	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};
	auto MapAxis = [this](UInputAction* Action, const FKey& Positive, const FKey& Negative)
	{
		MappingContext->MapKey(Action, Positive);
		FEnhancedActionKeyMapping& Neg = MappingContext->MapKey(Action, Negative);
		Neg.Modifiers.Add(NewObject<UInputModifierNegate>(MappingContext));
	};

	ThrustAction = MakeAction(TEXT("IA_ShipThrust"), EInputActionValueType::Axis1D);
	StrafeAction = MakeAction(TEXT("IA_ShipStrafe"), EInputActionValueType::Axis1D);
	LiftAction = MakeAction(TEXT("IA_ShipLift"), EInputActionValueType::Axis1D);
	RollAction = MakeAction(TEXT("IA_ShipRoll"), EInputActionValueType::Axis1D);
	LookAction = MakeAction(TEXT("IA_ShipLook"), EInputActionValueType::Axis2D);
	BoostAction = MakeAction(TEXT("IA_ShipBoost"), EInputActionValueType::Boolean);
	ExitAction = MakeAction(TEXT("IA_ShipExit"), EInputActionValueType::Boolean);
	ThrottleAction = MakeAction(TEXT("IA_ShipThrottle"), EInputActionValueType::Axis1D);
	MappingContext->MapKey(ThrottleAction, EKeys::MouseWheelAxis);
	MapAxis(ThrottleAction, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down);

	MapAxis(ThrustAction, ForwardKey, BackKey);
	MapAxis(StrafeAction, RightKey, LeftKey);
	MapAxis(LiftAction, UpKey, DownKey);
	MapAxis(RollAction, RollRightKey, RollLeftKey);
	MappingContext->MapKey(LookAction, EKeys::Mouse2D);
	MappingContext->MapKey(BoostAction, BoostKey);
	MappingContext->MapKey(ExitAction, ExitKey);

	// Gamepad: left stick flies, right stick looks, triggers lift, shoulders roll.
	MappingContext->MapKey(ThrustAction, EKeys::Gamepad_LeftY);
	MappingContext->MapKey(StrafeAction, EKeys::Gamepad_LeftX);
	MapAxis(LiftAction, EKeys::Gamepad_RightTriggerAxis, EKeys::Gamepad_LeftTriggerAxis);
	MapAxis(RollAction, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_LeftShoulder);
	MappingContext->MapKey(LookAction, EKeys::Gamepad_Right2D);
	MappingContext->MapKey(BoostAction, EKeys::Gamepad_LeftThumbstick);
	MappingContext->MapKey(ExitAction, ExitGamepadKey);
}

void AKCShipPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input || !MappingContext)
	{
		return;
	}
	auto BindAxis = [this, Input](UInputAction* Action, void (AKCShipPawn::*Setter)(const FInputActionValue&))
	{
		Input->BindAction(Action, ETriggerEvent::Triggered, this, Setter);
		// Releasing a key must zero the axis.
		Input->BindAction(Action, ETriggerEvent::Completed, this, Setter);
	};
	BindAxis(ThrustAction, &AKCShipPawn::SetThrust);
	BindAxis(StrafeAction, &AKCShipPawn::SetStrafe);
	BindAxis(LiftAction, &AKCShipPawn::SetLift);
	BindAxis(RollAction, &AKCShipPawn::SetRoll);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AKCShipPawn::AddLook);
	Input->BindAction(BoostAction, ETriggerEvent::Started, this, &AKCShipPawn::StartBoost);
	Input->BindAction(BoostAction, ETriggerEvent::Completed, this, &AKCShipPawn::StopBoost);
	Input->BindAction(ExitAction, ETriggerEvent::Started, this, &AKCShipPawn::Disembark);
	// Started fires once per wheel notch / d-pad press.
	Input->BindAction(ThrottleAction, ETriggerEvent::Started, this, &AKCShipPawn::ScrollThrottle);
}

void AKCShipPawn::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	if (const APlayerController* PC = Cast<APlayerController>(NewController))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(MappingContext, 2);
		}
	}
}

void AKCShipPawn::UnPossessed()
{
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->RemoveMappingContext(MappingContext);
		}
	}
	ThrustInput = StrafeInput = LiftInput = RollInput = 0.f;
	LookInput = FVector2D::ZeroVector;
	bBoosting = false;
	Super::UnPossessed();
}

void AKCShipPawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Steer in the nose's frame (actor rotation plus NoseYaw), then convert back to the actor.
	const FQuat NoseOffset = FRotator(0.f, NoseYaw, 0.f).Quaternion();
	FQuat Nose = GetActorQuat() * NoseOffset;
	const float RollDelta = RollInput * RollRate * DeltaTime;
	Nose = Nose * FRotator(LookInput.Y * LookSensitivity, LookInput.X * LookSensitivity, RollDelta).Quaternion();
	LookInput = FVector2D::ZeroVector;
	if (bAutoLevelRoll && FMath::IsNearlyZero(RollInput))
	{
		FRotator Level = Nose.Rotator();
		Level.Roll = FMath::FInterpTo(Level.Roll, 0.f, DeltaTime, 1.5f);
		Nose = Level.Quaternion();
	}
	SetActorRotation(Nose * NoseOffset.Inverse());

	// Thrust in the nose's frame, then integrate. Throttle scales the base speed; boost multiplies on top.
	const bool bBoostActive = BoostTank.Update(bBoosting, DeltaTime);
	const float SpeedScale = Throttle * (bBoostActive ? BoostMultiplier : 1.f);
	const FVector LocalThrust = FVector(ThrustInput, StrafeInput, LiftInput).GetClampedToMaxSize(1.f) * Acceleration * SpeedScale;
	Velocity = StepVelocity(Velocity, Nose.RotateVector(LocalThrust), Drag, MaxSpeed * SpeedScale, DeltaTime);

	FVector Move = Velocity * DeltaTime;
	if (Move.IsNearlyZero())
	{
		ShowReadout(bBoostActive, nullptr);
		return;
	}

	// Sweep the fitted box; slide along whatever it hits.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KCShipMove), false, this);
	if (Pilot.IsValid())
	{
		Params.AddIgnoredActor(Pilot.Get());
	}
	TArray<AActor*> Attached;
	GetAttachedActors(Attached, true, true);
	Params.AddIgnoredActors(Attached);

	const FVector Start = CollisionBox->GetComponentLocation();
	FHitResult Hit;
	const bool bHit = GetWorld()->SweepSingleByChannel(Hit, Start, Start + Move, CollisionBox->GetComponentQuat(), ECC_Pawn,
		FCollisionShape::MakeBox(CollisionBox->GetScaledBoxExtent()), Params);
	// Starting overlapped (e.g. parked on its landing pad) must not trap the ship.
	const AActor* BlockedBy = nullptr;
	if (bHit && !Hit.bStartPenetrating)
	{
		Move *= FMath::Max(0.f, Hit.Time - 0.01f);
		Velocity = FVector::VectorPlaneProject(Velocity, Hit.ImpactNormal);
		BlockedBy = Hit.GetActor();
	}
	AddActorWorldOffset(Move);
	ShowReadout(bBoostActive, BlockedBy);
}

void AKCShipPawn::ShowReadout(bool bBoostActive, const AActor* BlockedBy) const
{
#if !UE_BUILD_SHIPPING
	if (!bShowFlightReadout || !GEngine || !Controller)
	{
		return;
	}
	const FString Tank = BoostTank.bLockedOut ? TEXT("recharging") : (bBoostActive ? TEXT("BOOSTING") : TEXT("ready"));
	GEngine->AddOnScreenDebugMessage(41001, 0.f, FColor::Cyan,
		FString::Printf(TEXT("Throttle %d%%   Speed %d m/s   Boost %.1f/%.0fs (%s)"),
			FMath::RoundToInt(Throttle * 100.f), FMath::RoundToInt(Velocity.Size() / 100.f), BoostTank.Charge, BoostTank.Capacity, *Tank));
	if (BlockedBy)
	{
		GEngine->AddOnScreenDebugMessage(41002, 1.5f, FColor::Yellow, FString::Printf(TEXT("Blocked by %s"), *BlockedBy->GetActorNameOrLabel()));
	}
#endif
}

bool AKCShipPawn::IsSeatChangeCoolingDown() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() - LastSeatChangeTime < 0.5;
}

bool AKCShipPawn::Board(ACharacter* NewPilot, USceneComponent* Seat)
{
	APlayerController* PC = NewPilot ? Cast<APlayerController>(NewPilot->GetController()) : nullptr;
	if (!PC || !Seat || !CanBeBoarded())
	{
		return false;
	}
	LastSeatChangeTime = GetWorld()->GetTimeSeconds();
	Pilot = NewPilot;
	PilotSeat = Seat;
	if (UCharacterMovementComponent* Movement = NewPilot->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	NewPilot->SetActorHiddenInGame(true);
	NewPilot->SetActorEnableCollision(false);
	NewPilot->AttachToComponent(ShipRoot, FAttachmentTransformRules::KeepWorldTransform);
	Velocity = FVector::ZeroVector;
	PC->Possess(this);
	return true;
}

void AKCShipPawn::Disembark()
{
	ACharacter* Body = Pilot.Get();
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!Body || !PC || IsSeatChangeCoolingDown())
	{
		return;
	}
	LastSeatChangeTime = GetWorld()->GetTimeSeconds();

	// Stand up just behind the seat (relative to the nose), on the deck below it.
	const FVector NoseForward = (GetActorQuat() * FRotator(0.f, NoseYaw, 0.f).Quaternion()).GetForwardVector();
	const USceneComponent* Seat = PilotSeat.Get();
	const FVector SeatLocation = Seat ? Seat->GetComponentLocation() : GetActorLocation();
	const float HalfHeight = Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector StandPoint = SeatLocation - NoseForward * 100.f + FVector(0.f, 0.f, HalfHeight);

	// The deck is part of the ship, so this trace must not ignore the ship.
	FHitResult Floor;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KCShipExit), false, Body);
	const FVector TraceStart = SeatLocation - NoseForward * 100.f + FVector(0.f, 0.f, 100.f);
	if (GetWorld()->LineTraceSingleByChannel(Floor, TraceStart, TraceStart - FVector(0.f, 0.f, 400.f), ECC_Visibility, Params))
	{
		StandPoint = Floor.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 5.f);
	}

	Body->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Body->SetActorLocationAndRotation(StandPoint, FRotator(0.f, NoseForward.Rotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Body->SetActorHiddenInGame(false);
	Body->SetActorEnableCollision(true);
	if (UCharacterMovementComponent* Movement = Body->GetCharacterMovement())
	{
		Movement->SetMovementMode(MOVE_Walking);
	}
	// Leaving the seat stops the ship where it is.
	Velocity = FVector::ZeroVector;
	Pilot.Reset();
	PilotSeat.Reset();
	PC->Possess(Body);
}
