#include "KC/KCRevolverComponent.h"

#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "DrawDebugHelpers.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
	/** Writes the aim blend into the anim BP's "AimWeight" variable, which drives its upper-body layered blend. */
	void PushAimWeight(const AActor* Owner, float Weight)
	{
		const ACharacter* Character = Cast<ACharacter>(Owner);
		UAnimInstance* Anim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
		if (!Anim)
		{
			return;
		}
		static const FName AimWeightName(TEXT("AimWeight"));
		FProperty* Prop = Anim->GetClass()->FindPropertyByName(AimWeightName);
		// Blueprint "Float" variables are doubles in UE5; accept either.
		if (FDoubleProperty* AsDouble = CastField<FDoubleProperty>(Prop))
		{
			AsDouble->SetPropertyValue_InContainer(Anim, Weight);
		}
		else if (FFloatProperty* AsFloat = CastField<FFloatProperty>(Prop))
		{
			AsFloat->SetPropertyValue_InContainer(Anim, Weight);
		}
	}
}

UKCRevolverComponent::UKCRevolverComponent()
{
	// Ticks only while the aim camera is blending.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	CastShadow = true;
}

void UKCRevolverComponent::BeginPlay()
{
	Super::BeginPlay();

	// Ride on the character's hand; the component's relative transform in the Blueprint is the grip offset.
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (USkeletalMeshComponent* Body = Character->GetMesh())
		{
			AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, HandSocket);
		}
		if (const UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			HipWalkSpeed = Movement->MaxWalkSpeed;
			bHipOrientToMovement = Movement->bOrientRotationToMovement;
			bHipUseControllerDesiredRotation = Movement->bUseControllerDesiredRotation;
		}
	}

	// The aim view blends the owner's own boom and camera, whatever the Blueprint set them to.
	Boom = GetOwner()->FindComponentByClass<USpringArmComponent>();
	Camera = GetOwner()->FindComponentByClass<UCameraComponent>();
	if (Boom.IsValid())
	{
		HipArmLength = Boom->TargetArmLength;
		HipSocketOffset = Boom->SocketOffset;
	}
	if (Camera.IsValid())
	{
		HipFieldOfView = Camera->FieldOfView;
	}

	if (APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		// The default pawn begins play before it is possessed, so bind input when a controller arrives.
		Pawn->ReceiveControllerChangedDelegate.AddDynamic(this, &UKCRevolverComponent::HandleControllerChanged);
		BindInput(Cast<APlayerController>(Pawn->GetController()));
	}
}

void UKCRevolverComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindInput();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ReloadTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void UKCRevolverComponent::StartAim()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (bAiming || !Character)
	{
		return;
	}
	bAiming = true;

	// Face where the camera looks so shots leave the gun toward the crosshair.
	if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = false;
		Movement->bUseControllerDesiredRotation = true;
		Movement->MaxWalkSpeed = HipWalkSpeed * AimWalkSpeedScale;
	}
	if (AimPose)
	{
		if (UAnimInstance* Anim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
		{
			Anim->PlaySlotAnimationAsDynamicMontage(AimPose, AimSlot, 0.15f, 0.15f, 1.f, 100000);
		}
	}
	SetComponentTickEnabled(true);
}

void UKCRevolverComponent::StopAim()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!bAiming || !Character)
	{
		return;
	}
	bAiming = false;

	if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = bHipOrientToMovement;
		Movement->bUseControllerDesiredRotation = bHipUseControllerDesiredRotation;
		Movement->MaxWalkSpeed = HipWalkSpeed;
	}
	if (UAnimInstance* Anim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
	{
		Anim->StopSlotAnimation(0.2f, AimSlot);
	}
	SetComponentTickEnabled(true);
}

void UKCRevolverComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const float Target = bAiming ? 1.f : 0.f;
	AimAlpha = FMath::FInterpTo(AimAlpha, Target, DeltaTime, AimBlendSpeed);
	if (FMath::IsNearlyEqual(AimAlpha, Target, 0.005f))
	{
		AimAlpha = Target;
		SetComponentTickEnabled(false);
	}

	if (Boom.IsValid())
	{
		Boom->TargetArmLength = FMath::Lerp(HipArmLength, AimArmLength, AimAlpha);
		Boom->SocketOffset = FMath::Lerp(HipSocketOffset, AimSocketOffset, AimAlpha);
	}
	if (Camera.IsValid())
	{
		Camera->SetFieldOfView(FMath::Lerp(HipFieldOfView, AimFieldOfView, AimAlpha));
	}
	PushAimWeight(GetOwner(), AimAlpha);
}

void UKCRevolverComponent::HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
	UnbindInput();
	BindInput(Cast<APlayerController>(NewController));
}

void UKCRevolverComponent::BindInput(APlayerController* PC)
{
	if (!PC || !PC->IsLocalController() || BoundController.Get() == PC)
	{
		return;
	}

	if (ULocalPlayer* LocalPlayer = PC->GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			if (WeaponMappingContext)
			{
				Subsystem->AddMappingContext(WeaponMappingContext, 1);
			}
		}
	}

	// Own input component pushed on the controller, so the weapon works on any character Blueprint.
	WeaponInput = NewObject<UEnhancedInputComponent>(GetOwner(), TEXT("RevolverInput"));
	WeaponInput->RegisterComponent();
	if (FireAction)
	{
		WeaponInput->BindAction(FireAction, ETriggerEvent::Started, this, &UKCRevolverComponent::Fire);
	}
	if (ReloadAction)
	{
		WeaponInput->BindAction(ReloadAction, ETriggerEvent::Started, this, &UKCRevolverComponent::StartReload);
	}
	if (AimAction)
	{
		// Hold to aim.
		WeaponInput->BindAction(AimAction, ETriggerEvent::Started, this, &UKCRevolverComponent::StartAim);
		WeaponInput->BindAction(AimAction, ETriggerEvent::Completed, this, &UKCRevolverComponent::StopAim);
		WeaponInput->BindAction(AimAction, ETriggerEvent::Canceled, this, &UKCRevolverComponent::StopAim);
	}
	PC->PushInputComponent(WeaponInput);
	BoundController = PC;
}

void UKCRevolverComponent::UnbindInput()
{
	APlayerController* PC = BoundController.Get();
	if (PC && WeaponInput)
	{
		PC->PopInputComponent(WeaponInput);
		if (ULocalPlayer* LocalPlayer = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				if (WeaponMappingContext)
				{
					Subsystem->RemoveMappingContext(WeaponMappingContext);
				}
			}
		}
	}
	if (WeaponInput)
	{
		WeaponInput->DestroyComponent();
		WeaponInput = nullptr;
	}
	BoundController.Reset();
}

FVector UKCRevolverComponent::GetMuzzleLocation() const
{
	static const FName MuzzleSocket(TEXT("Muzzle"));
	return DoesSocketExist(MuzzleSocket) ? GetSocketLocation(MuzzleSocket) : GetComponentTransform().TransformPosition(MuzzleOffset);
}

void UKCRevolverComponent::Fire()
{
	UWorld* World = GetWorld();
	if (!World || bReloading || World->GetTimeSeconds() - LastFireTime < FireInterval)
	{
		return;
	}

	if (!Magazine.TryConsume())
	{
		if (DryFireSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, DryFireSound, GetComponentLocation());
		}
		StartReload();
		return;
	}
	LastFireTime = World->GetTimeSeconds();

	// Aim down the camera so shots land on the screen centre, then draw the shot from the muzzle.
	FVector ViewLocation;
	FRotator ViewRotation;
	APawn* Pawn = Cast<APawn>(GetOwner());
	AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	if (Controller)
	{
		Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	}
	else
	{
		ViewLocation = GetMuzzleLocation();
		ViewRotation = GetComponentRotation();
	}

	const FVector AimEnd = ViewLocation + ViewRotation.Vector() * Range;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KCRevolverShot), true, GetOwner());
	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByChannel(Hit, ViewLocation, AimEnd, ECC_Visibility, Params);

	const FVector Muzzle = GetMuzzleLocation();
	const FVector ImpactPoint = bHit ? Hit.ImpactPoint : AimEnd;
	const FVector ShotDirection = (ImpactPoint - Muzzle).GetSafeNormal();

	if (bHit)
	{
		if (AActor* HitActor = Hit.GetActor())
		{
			UGameplayStatics::ApplyPointDamage(HitActor, Damage, ShotDirection, Hit, Controller, GetOwner(), UDamageType::StaticClass());
		}
		if (UPrimitiveComponent* HitComponent = Hit.GetComponent(); HitComponent && HitComponent->IsSimulatingPhysics())
		{
			HitComponent->AddImpulseAtLocation(ShotDirection * HitImpulse, Hit.ImpactPoint, Hit.BoneName);
		}
	}

	if (FireSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, FireSound, Muzzle);
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawDebugShots)
	{
		DrawDebugLine(World, Muzzle, ImpactPoint, FColor::Orange, false, 0.15f, 0, 1.5f);
		if (bHit)
		{
			DrawDebugPoint(World, ImpactPoint, 12.f, FColor::Red, false, 1.f);
		}
	}
#endif

	OnFired.Broadcast(Magazine.Rounds, bHit);
}

void UKCRevolverComponent::StartReload()
{
	UWorld* World = GetWorld();
	if (!World || bReloading || Magazine.IsFull())
	{
		return;
	}
	bReloading = true;
	World->GetTimerManager().SetTimer(ReloadTimer, this, &UKCRevolverComponent::FinishReload, ReloadSeconds, false);
}

void UKCRevolverComponent::FinishReload()
{
	bReloading = false;
	Magazine.Refill();
	OnReloaded.Broadcast(Magazine.Rounds);
}
