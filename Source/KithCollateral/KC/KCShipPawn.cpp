#include "KC/KCShipPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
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
#include "Kismet/KismetSystemLibrary.h"

AKCShipPawn::AKCShipPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

#if WITH_EDITORONLY_DATA
	// A flying ship leaves its World Partition cell; streaming it out would unload the ship (and its pilot) mid-flight.
	bIsSpatiallyLoaded = false;
#endif

	ShipRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ShipRoot"));
	ShipRoot->SetMobility(EComponentMobility::Movable);
	RootComponent = ShipRoot;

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

	RefitHull();
	BuildInput();

	if (StreamingRangeOverride > 0.f)
	{
		// The override is per streaming partition and resets each play session. L_Proto_01 uses a runtime hash set
		// (partitions named by the level's runtime settings); the indexed form covers spatial-hash levels.
		// shortcut: console overrides are compiled out of Shipping; set the partition loading range in the level before release.
		for (const TCHAR* Partition : { TEXT("MainGrid"), TEXT("MainLayer") })
		{
			UKismetSystemLibrary::ExecuteConsoleCommand(this,
				FString::Printf(TEXT("wp.Runtime.OverrideRuntimeLoadingRange -grid=%s -range=%.0f"), Partition, StreamingRangeOverride));
		}
		for (int32 Grid = 0; Grid < 4; ++Grid)
		{
			UKismetSystemLibrary::ExecuteConsoleCommand(this,
				FString::Printf(TEXT("wp.Runtime.OverrideRuntimeSpatialHashLoadingRange -grid=%d -range=%.0f"), Grid, StreamingRangeOverride));
		}
	}
	// Chase camera sits behind the nose, not behind the actor's X axis.
	CameraBoom->SetRelativeRotation(FRotator(0.f, NoseYaw, 0.f));
}

void AKCShipPawn::FitHullParts()
{
	// One box per visible mesh part, oriented with the part, so the ship collides close to its real outline.
	HullParts.Reset();
	HullBoundsLocal = FBox(ForceInit);
	const FTransform ActorTransform = GetActorTransform();
	TArray<UStaticMeshComponent*> Meshes;
	GetComponents<UStaticMeshComponent>(Meshes, /*bIncludeFromChildActors=*/true);
	// Vehicles attached to this shell count as hull; a riding pilot (and their gun) does not.
	TArray<AActor*> Attached;
	GetAttachedActors(Attached, true, true);
	for (const AActor* Rider : Attached)
	{
		if (!Rider->IsA<APawn>())
		{
			TArray<UStaticMeshComponent*> RiderMeshes;
			Rider->GetComponents<UStaticMeshComponent>(RiderMeshes);
			Meshes.Append(RiderMeshes);
		}
	}
	for (const UStaticMeshComponent* Mesh : Meshes)
	{
		if (!Mesh->IsVisible() || !Mesh->GetStaticMesh())
		{
			continue;
		}
		const FBox MeshBox = Mesh->GetStaticMesh()->GetBoundingBox();
		const FTransform PartToActor = Mesh->GetComponentTransform().GetRelativeTransform(ActorTransform);
		const FVector Extent = MeshBox.GetExtent() * PartToActor.GetScale3D().GetAbs();
		if (Extent.GetMax() < MinHullPartSize)
		{
			continue;
		}
		HullParts.Add({ FTransform(PartToActor.GetRotation(), PartToActor.TransformPosition(MeshBox.GetCenter())), Extent });
		HullBoundsLocal += MeshBox.TransformBy(PartToActor);
	}
	// Largest parts first; the cap keeps the per-frame sweep count bounded.
	HullParts.Sort([](const FHullPart& A, const FHullPart& B) { return A.Extent.X * A.Extent.Y * A.Extent.Z > B.Extent.X * B.Extent.Y * B.Extent.Z; });
	if (HullParts.Num() > MaxHullParts)
	{
		HullParts.SetNum(MaxHullParts);
	}
}

void AKCShipPawn::RefitHull()
{
	FitHullParts();
	if (bCameraFromSize && HullBoundsLocal.IsValid)
	{
		const float Size = HullBoundsLocal.GetExtent().Size();
		CameraBoom->TargetArmLength = FMath::Clamp(Size * 3.5f, 600.f, 8000.f);
		CameraBoom->SocketOffset = FVector(0.f, 0.f, FMath::Clamp(Size * 0.8f, 150.f, 2000.f));
	}
}

bool AKCShipPawn::IsNearHull(const FVector& Location, float Range) const
{
	return bBoardAnywhere && HullBoundsLocal.IsValid
		&& HullBoundsLocal.ComputeSquaredDistanceToPoint(GetActorTransform().InverseTransformPosition(Location)) <= FMath::Square(Range);
}

bool AKCShipPawn::SweepHull(const FVector& Move, FHitResult& OutHit) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KCShipMove), false, this);
	if (Pilot.IsValid())
	{
		Params.AddIgnoredActor(Pilot.Get());
	}
	TArray<AActor*> Attached;
	GetAttachedActors(Attached, true, true);
	Params.AddIgnoredActors(Attached);

	const FTransform ActorTransform = GetActorTransform();
	bool bBlocked = false;
	for (const FHullPart& Part : HullParts)
	{
		const FTransform World = Part.Local * ActorTransform;
		const FVector Start = World.GetLocation();
		FHitResult Hit;
		// Parts already touching something (e.g. landing gear on the pad) must not trap the ship.
		if (GetWorld()->SweepSingleByChannel(Hit, Start, Start + Move, World.GetRotation(), ECC_Pawn, FCollisionShape::MakeBox(Part.Extent), Params)
			&& !Hit.bStartPenetrating && (!bBlocked || Hit.Time < OutHit.Time))
		{
			OutHit = Hit;
			bBlocked = true;
		}
#if ENABLE_DRAW_DEBUG
		if (bDrawHull)
		{
			DrawDebugBox(GetWorld(), Start, Part.Extent, World.GetRotation(), FColor::Green, false, -1.f, 0, 4.f);
		}
#endif
	}
	return bBlocked;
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

	// Sweep the hull boxes; slide along whatever they hit first.
	FHitResult Hit;
	const AActor* BlockedBy = nullptr;
	if (SweepHull(Move, Hit))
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
	// Seatless vehicles (bBoardAnywhere) are boarded without a seat.
	if (!PC || (!Seat && !bBoardAnywhere) || !CanBeBoarded())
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

	const FVector NoseForward = (GetActorQuat() * FRotator(0.f, NoseYaw, 0.f).Quaternion()).GetForwardVector();
	const USceneComponent* Seat = PilotSeat.Get();
	const float HalfHeight = Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	// With a seat: stand up just behind it (relative to the nose), on the deck below.
	// Without (cars, small ships): stand on the roof, so leaving mid-air doesn't drop the pilot.
	FVector Probe;
	float ProbeDepth = 400.f;
	if (Seat)
	{
		Probe = Seat->GetComponentLocation() - NoseForward * 100.f + FVector(0.f, 0.f, 100.f);
	}
	else
	{
		const FVector Top = GetActorTransform().TransformPosition(FVector(HullBoundsLocal.GetCenter().X, HullBoundsLocal.GetCenter().Y, HullBoundsLocal.Max.Z));
		Probe = Top + FVector(0.f, 0.f, 200.f);
		ProbeDepth = HullBoundsLocal.GetSize().Z + 400.f;
	}
	FVector StandPoint = Probe + FVector(0.f, 0.f, HalfHeight);

	// The deck / roof is part of the vehicle, so this trace must not ignore it.
	FHitResult Floor;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KCShipExit), false, Body);
	if (GetWorld()->LineTraceSingleByChannel(Floor, Probe, Probe - FVector(0.f, 0.f, ProbeDepth), ECC_Visibility, Params))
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
