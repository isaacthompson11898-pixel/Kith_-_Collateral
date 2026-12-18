#include "KC/KCRevolverComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

UKCRevolverComponent::UKCRevolverComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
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
