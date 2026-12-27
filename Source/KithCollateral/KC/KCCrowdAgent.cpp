#include "KC/KCCrowdAgent.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "KC/KCWardVolume.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Coat colours by Morpheus Appearance::coatColour (0-6). Greybox only: the art pass replaces them.
	const FLinearColor CoatColours[] = {
		FLinearColor(0.08f, 0.08f, 0.09f), FLinearColor(0.35f, 0.30f, 0.22f), FLinearColor(0.15f, 0.22f, 0.35f),
		FLinearColor(0.40f, 0.12f, 0.10f), FLinearColor(0.20f, 0.30f, 0.18f), FLinearColor(0.55f, 0.55f, 0.52f),
		FLinearColor(0.45f, 0.30f, 0.05f) };
}

AKCCrowdAgent::AKCCrowdAgent()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;

	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(35.f, 90.f);
	Capsule->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
	RootComponent = Capsule;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Capsule);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.8f)); // engine cylinder is 100 cm tall, centred
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		Body->SetStaticMesh(Cylinder.Object);
	}

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Capsule);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(14.f);
	Label->SetHiddenInGame(true);
}

void AKCCrowdAgent::Setup(AKCWardVolume* InVolume, int32 InWardId, int32 InSlot, const FKCCrowdReadout& InReadout)
{
	Volume = InVolume;
	WardId = InWardId;
	Slot = InSlot;
	// Each person walks their own way, the same way every time the area loads.
	Stream.Initialize(int32(HashCombine(GetTypeHash(InWardId), GetTypeHash(InSlot))));
	WalkSpeed *= Stream.FRandRange(0.8f, 1.2f);
	// Known faces show who they are; everyone else only once scanned.
	ApplyReadout(InReadout, InReadout.bKnown);
	Pause();
}

void AKCCrowdAgent::ApplyReadout(const FKCCrowdReadout& InReadout, bool bInScanned)
{
	Readout = InReadout;
	bScanned = bScanned || bInScanned;
	RefreshLook();
}

void AKCCrowdAgent::RefreshLook()
{
	if (!Coat && Body->GetMaterial(0))
	{
		Coat = Body->CreateDynamicMaterialInstance(0);
	}
	if (Coat)
	{
		// BasicShapeMaterial's colour parameter.
		Coat->SetVectorParameterValue(TEXT("Color"), CoatColours[FMath::Clamp(Readout.Tint, 0, 6)]);
	}
	FString Text = Readout.Title;
	if (!Readout.Detail.IsEmpty())
	{
		Text += TEXT("\n") + Readout.Detail;
	}
	if (!Readout.Memory.IsEmpty())
	{
		Text += TEXT("\n\"") + Readout.Memory + TEXT("\"");
	}
	Label->SetText(FText::FromString(Text));
	Label->SetTextRenderColor(Readout.bKnown ? FColor(255, 210, 90) : FColor(200, 200, 200));
	Label->SetHiddenInGame(!bScanned);
}

void AKCCrowdAgent::Pause()
{
	bWalking = false;
	PauseLeft = Stream.FRandRange(MinPause, FMath::Max(MinPause, MaxPause));
}

void AKCCrowdAgent::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Volume)
	{
		return;
	}
	if (!bWalking)
	{
		PauseLeft -= DeltaSeconds;
		if (PauseLeft > 0.f)
		{
			return;
		}
		FVector Next;
		if (!Volume->PickWalkTarget(GetActorLocation(), Stream, Next))
		{
			Pause();
			return;
		}
		// Stay on this agent's ground height: the greybox street is flat, and a target on a deck or roof isn't a walk.
		if (FMath::Abs(Next.Z + Capsule->GetScaledCapsuleHalfHeight() - GetActorLocation().Z) > 60.f)
		{
			Pause();
			return;
		}
		Target = FVector(Next.X, Next.Y, GetActorLocation().Z);
		bWalking = true;
	}

	const FVector Here = GetActorLocation();
	const FVector ToTarget = Target - Here;
	const float Distance = ToTarget.Size2D();
	if (Distance < 30.f)
	{
		Pause();
		return;
	}
	const FVector Step = ToTarget.GetSafeNormal2D() * FMath::Min(Distance, WalkSpeed * DeltaSeconds);
	SetActorRotation(Step.Rotation());
	FHitResult Hit;
	SetActorLocation(Here + Step, /*bSweep=*/true, &Hit);
	if (Hit.bBlockingHit)
	{
		// A wall, a sign post, the player or another walker: stop and choose somewhere else.
		Pause();
	}
}
