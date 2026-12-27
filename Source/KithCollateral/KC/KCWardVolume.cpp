#include "KC/KCWardVolume.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "KC/KCCrowdAgent.h"
#include "KC/KCWardLogic.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AKCWardVolume::AKCWardVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	// The pivot is street level; the box sits on it (OnConstruction sizes it).
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	Area->SetupAttachment(RootComponent);
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->SetHiddenInGame(true);
	AgentClass = AKCCrowdAgent::StaticClass();
}

namespace
{
	constexpr float StreetBelow = 200.f;
}

void AKCWardVolume::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Default size covers an AKCGreyboxStreet (about 110 x 100 m) when placed over its middle.
	Area->SetBoxExtent(HalfSize);
	Area->SetRelativeLocation(FVector(0.f, 0.f, HalfSize.Z - StreetBelow));
}

bool AKCWardVolume::Contains(const FVector& WorldLocation) const
{
	const FVector Local = Area->GetComponentTransform().InverseTransformPosition(WorldLocation);
	return FMath::Abs(Local.X) <= HalfSize.X && FMath::Abs(Local.Y) <= HalfSize.Y && FMath::Abs(Local.Z) <= HalfSize.Z;
}

void AKCWardVolume::BeginPlay()
{
	Super::BeginPlay();
	UKCWorldSimSubsystem* Sim = GetGameInstance() ? GetGameInstance()->GetSubsystem<UKCWorldSimSubsystem>() : nullptr;
	if (!Sim)
	{
		return;
	}
	Ward = Sim->ResolveWardVolume(Level, WardCode);
	if (Ward.Id < 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: level %d has no wards; no crowd"), *GetName(), int32(Level));
		return;
	}
	if (!WardCode.IsEmpty() && Ward.Code != WardCode)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no ward %s on this level; using %s"), *GetName(), *WardCode, *Ward.Code);
	}
	for (TActorIterator<AKCWardVolume> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->GetWard().Id == Ward.Id)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s and %s are both %s: the same people will stand in both"), *GetName(), *It->GetName(), *Ward.Code);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("%s is %s (%s)%s"), *GetName(), *Ward.Name, *Ward.Code, Ward.bPopulated ? TEXT("") : TEXT(", crowd only"));
	// Next tick: the greybox street builds its buildings in its own BeginPlay, and the crowd must stand between them.
	GetWorldTimerManager().SetTimerForNextTick(this, &AKCWardVolume::SpawnCrowd);
}

void AKCWardVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearCrowd();
	Super::EndPlay(EndPlayReason);
}

bool AKCWardVolume::StreetAt(const FVector2D& Local, FVector& OutLocation) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const FTransform& T = GetActorTransform();
	const FVector Top = T.TransformPosition(FVector(Local.X, Local.Y, HalfSize.Z * 2.f - StreetBelow));
	const FVector Bottom = T.TransformPosition(FVector(Local.X, Local.Y, -StreetBelow));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KCWardStreet), false, this);
	for (const AKCCrowdAgent* Agent : Agents)
	{
		Params.AddIgnoredActor(Agent);
	}
	// Ground: the highest static surface in the column.
	FHitResult Ground;
	if (!World->LineTraceSingleByChannel(Ground, Top, Bottom, ECC_WorldStatic, Params) || Ground.ImpactNormal.Z < 0.7f)
	{
		return false;
	}
	// A street has open sky above it; anything overhead means inside or under a building.
	FHitResult Cover;
	const FVector Up = Ground.ImpactPoint + FVector(0.f, 0.f, 150.f);
	if (World->LineTraceSingleByChannel(Cover, Up, Up + FVector(0.f, 0.f, OpenSkyCheck), ECC_WorldStatic, Params))
	{
		return false;
	}
	// Roofs and the tops of hanging signs have open sky too: only ground near the pivot's height is street.
	if (FMath::Abs(Ground.ImpactPoint.Z - GetActorLocation().Z) > StreetTolerance)
	{
		return false;
	}
	// A trace that starts inside a solid building doesn't hit it, so a building taller than the box would pass both
	// checks above. Someone standing there would overlap it: that catches it, and keeps people off walls.
	const FVector Standing = Ground.ImpactPoint + FVector(0.f, 0.f, 92.f);
	if (World->OverlapAnyTestByChannel(Standing, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeCapsule(35.f, 90.f), Params))
	{
		return false;
	}
	OutLocation = Ground.ImpactPoint;
	return true;
}

bool AKCWardVolume::FindStreetSpot(uint32 Slot, uint32 Try, FVector& OutLocation) const
{
	double X = 0.0, Y = 0.0;
	kc_ward::SlotSpot(TCHAR_TO_UTF8(*Ward.Code), Slot, Try, HalfSize.X, HalfSize.Y, X, Y);
	return StreetAt(FVector2D(X, Y), OutLocation);
}

bool AKCWardVolume::PickWalkTarget(const FVector& From, FRandomStream& Stream, FVector& OutLocation) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const FVector Local = GetActorTransform().InverseTransformPosition(From);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KCWardWalk), false, this);
	for (const AKCCrowdAgent* Agent : Agents)
	{
		Params.AddIgnoredActor(Agent);
	}
	for (int32 Try = 0; Try < 8; ++Try)
	{
		// Somewhere near, inside the volume. A straight line to a random point in the block nearly always hits a building.
		const FVector2D Candidate(FMath::Clamp(Local.X + Stream.FRandRange(-WalkRange, WalkRange), -HalfSize.X, HalfSize.X),
			FMath::Clamp(Local.Y + Stream.FRandRange(-WalkRange, WalkRange), -HalfSize.Y, HalfSize.Y));
		FVector Ground;
		if (!StreetAt(Candidate, Ground))
		{
			continue;
		}
		// Nothing in the way at waist height.
		FHitResult Blocked;
		const FVector Waist(0.f, 0.f, 50.f);
		if (World->LineTraceSingleByChannel(Blocked, From - FVector(0.f, 0.f, 40.f), Ground + Waist, ECC_WorldStatic, Params))
		{
			continue;
		}
		OutLocation = Ground;
		return true;
	}
	return false;
}

void AKCWardVolume::SpawnCrowd()
{
	ClearCrowd();
	UWorld* World = GetWorld();
	UKCWorldSimSubsystem* Sim = GetGameInstance() ? GetGameInstance()->GetSubsystem<UKCWorldSimSubsystem>() : nullptr;
	if (!World || !Sim || Ward.Id < 0 || !AgentClass)
	{
		return;
	}
	// Busier wards get bigger crowds (Ward.CrowdScale, 0.25 to 3).
	const int32 Count = FMath::Clamp(FMath::RoundToInt(BaseCrowd * Ward.CrowdScale), 0, MaxCrowd);
	int32 Placed = 0;
	for (int32 Slot = 0; Slot < Count; ++Slot)
	{
		FVector Ground;
		bool bFound = false;
		for (uint32 Try = 0; Try < 12 && !bFound; ++Try)
		{
			bFound = FindStreetSpot(uint32(Slot), Try, Ground);
		}
		if (!bFound)
		{
			continue;
		}
		FActorSpawnParameters Spawn;
		Spawn.Owner = this;
		Spawn.ObjectFlags |= RF_Transient;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
		const FVector Where = Ground + FVector(0.f, 0.f, 92.f); // capsule half height plus a little
		AKCCrowdAgent* Agent = World->SpawnActor<AKCCrowdAgent>(AgentClass, Where, FRotator(0.f, float(Slot * 37 % 360), 0.f), Spawn);
		if (!Agent)
		{
			continue;
		}
		Agent->Setup(this, Ward.Id, Slot, Sim->GetCrowdReadout(Ward.Id, Slot));
		Agents.Add(Agent);
		++Placed;
	}
	UE_LOG(LogTemp, Display, TEXT("%s: %d of %d crowd placed in %s"), *GetName(), Placed, Count, *Ward.Name);
}

void AKCWardVolume::ClearCrowd()
{
	for (AKCCrowdAgent* Agent : Agents)
	{
		if (IsValid(Agent))
		{
			Agent->Destroy();
		}
	}
	Agents.Reset();
}

#if !UE_BUILD_SHIPPING
namespace
{
	/** The crowd member Ren is looking at: in front of the camera, nearest first, within 15 m. */
	AKCCrowdAgent* AgentInView(UWorld* World)
	{
		const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(World, 0);
		if (!Camera)
		{
			return nullptr;
		}
		const FVector Eye = Camera->GetCameraLocation();
		const FVector Facing = Camera->GetCameraRotation().Vector();
		AKCCrowdAgent* Best = nullptr;
		float BestDistance = 1500.f;
		for (TActorIterator<AKCCrowdAgent> It(World); It; ++It)
		{
			const FVector To = It->GetActorLocation() - Eye;
			const float Distance = To.Size();
			if (Distance < BestDistance && FVector::DotProduct(To.GetSafeNormal(), Facing) > 0.8f)
			{
				Best = *It;
				BestDistance = Distance;
			}
		}
		return Best;
	}

	FAutoConsoleCommandWithWorldAndArgs InteractCommand(TEXT("KC.Ward.Interact"),
		TEXT("KC.Ward.Interact [scanned|questioned|violence|helped|witnessed]: deal with the crowd member in view (default scanned)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
			UKCWorldSimSubsystem* Sim = Game ? Game->GetSubsystem<UKCWorldSimSubsystem>() : nullptr;
			AKCCrowdAgent* Agent = AgentInView(World);
			if (!Sim || !Agent)
			{
				UE_LOG(LogTemp, Display, TEXT("Nobody in view"));
				return;
			}
			EKCInteraction Why = EKCInteraction::Scanned;
			const FString Kind = Args.Num() > 0 ? Args[0].ToLower() : FString();
			if (Kind == TEXT("questioned")) Why = EKCInteraction::Questioned;
			else if (Kind == TEXT("violence")) Why = EKCInteraction::Violence;
			else if (Kind == TEXT("helped")) Why = EKCInteraction::Helped;
			else if (Kind == TEXT("witnessed")) Why = EKCInteraction::Witnessed;
			const FKCPromoteResult Result = Sim->Interact(Agent->GetWardId(), Agent->GetSlot(), Why);
			Agent->ApplyReadout(Result.Readout, /*bScanned=*/true);
			if (Result.bPromoted)
			{
				UE_LOG(LogTemp, Display, TEXT("%s%s: %s / %s"), *Result.Readout.Title, Result.bKnownBefore ? TEXT(" (known)") : TEXT(" (promoted)"),
					*Result.Readout.Detail, *Result.Readout.Memory);
			}
			else
			{
				UE_LOG(LogTemp, Display, TEXT("%s stays in the crowd (%s); %d promotions left today"), *Result.Readout.Title, *Result.Refused,
					Sim->GetPromotionsLeft());
			}
		}));

	FAutoConsoleCommandWithWorld WhereCommand(TEXT("KC.Ward.Where"), TEXT("KC.Ward.Where: the ward the camera is in"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(World, 0);
			UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
			UKCWorldSimSubsystem* Sim = Game ? Game->GetSubsystem<UKCWorldSimSubsystem>() : nullptr;
			if (!Camera || !Sim)
			{
				return;
			}
			const FVector Here = Camera->GetCameraLocation();
			for (TActorIterator<AKCWardVolume> It(World); It; ++It)
			{
				// A placed volume wins over the grid: level design set it.
				if (It->Contains(Here))
				{
					UE_LOG(LogTemp, Display, TEXT("%s (%s), placed by %s"), *It->GetWard().Name, *It->GetWard().Code, *It->GetName());
					return;
				}
			}
			const FKCWardView Ward = Sim->GetWardAt(EKCLevel::Foundation, Here);
			UE_LOG(LogTemp, Display, TEXT("%s"), Ward.Id < 0 ? TEXT("Outside the Foundation's wards") : *FString::Printf(TEXT("%s (%s)"), *Ward.Name, *Ward.Code));
		}));
}
#endif
