#include "KC/KCGreyboxStreet.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "KC/KCBuildingShell.h"
#include "UObject/ConstructorHelpers.h"

AKCGreyboxStreet::AKCGreyboxStreet()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Ground = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ground"));
	Ground->SetupAttachment(RootComponent);
	Ground->SetMobility(EComponentMobility::Movable); // resized when the street is built
	Ground->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Ground->SetStaticMesh(Cube.Object);
	}
}

void AKCGreyboxStreet::BeginPlay()
{
	Super::BeginPlay();
	BuildStreet();
}

void AKCGreyboxStreet::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearStreet();
	Super::EndPlay(EndPlayReason);
}

void AKCGreyboxStreet::ClearStreet()
{
	for (AKCBuildingShell* Building : Buildings)
	{
		if (IsValid(Building))
		{
			Building->Destroy();
		}
	}
	Buildings.Reset();
}

void AKCGreyboxStreet::BuildStreet()
{
	ClearStreet();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Ground under everything, just below the buildings' own floors.
	const double GroundThickness = 50.0;
	Ground->SetRelativeScale3D(FVector(Size.X, Size.Y, GroundThickness) / 100.0); // engine cube is 100 cm
	Ground->SetRelativeLocation(FVector(Size.X * 0.5, Size.Y * 0.5, -GroundThickness * 0.5 - 1.0));

	const FKCNeighbourhood Area = FKCStreetGenerator::Generate(Profile, Size, Seed);
	for (int32 Index = 0; Index < Area.Plots.Num(); ++Index)
	{
		const FKCStreetPlot& Plot = Area.Plots[Index];
		const FTransform Local(FRotator(0.0, Plot.QuarterTurns * 90.0, 0.0), FVector(Plot.Corner.X, Plot.Corner.Y, 0.0));

		FActorSpawnParameters Spawn;
		Spawn.Owner = this;
		Spawn.ObjectFlags |= RF_Transient; // rebuilt from the profile, never saved into the map
		Spawn.bDeferConstruction = true;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform Where = Local * GetActorTransform();
		AKCBuildingShell* Building = World->SpawnActor<AKCBuildingShell>(AKCBuildingShell::StaticClass(), Where, Spawn);
		if (!Building)
		{
			continue;
		}
		Building->bBuildOnBeginPlay = false;
		Building->bUseSavedLayout = false;
		Building->Footprint.Points = { FVector2D(0.0, 0.0), FVector2D(Plot.Frontage, 0.0), FVector2D(Plot.Frontage, Plot.Depth), FVector2D(0.0, Plot.Depth) };
		Building->Footprint.Height = Plot.Storeys * Building->Params.StoreyHeight + 1.f; // 1 cm spare so rounding never drops a storey
		Building->Footprint.EntrancePoint = FVector2D(Plot.Frontage * 0.5, 0.0);
		Building->Footprint.Variation = Index + 1; // plots come in few sizes: keeps two of the same size from being twins
		if (Plot.bStreetAtLowX)
		{
			Building->OtherStreetSides.Add(FIntPoint(-1, 0));
		}
		if (Plot.bStreetAtHighX)
		{
			Building->OtherStreetSides.Add(FIntPoint(1, 0));
		}
		Building->FacadeParams = FacadeParams;
		Building->FacadeParams.MaxSignReach = FMath::Min(FacadeParams.MaxSignReach, Plot.NarrowestStreet * Profile.SignReachShare);
		Building->FinishSpawning(Where);
		Building->BuildInterior();
		Buildings.Add(Building);
	}
	UE_LOG(LogTemp, Log, TEXT("Streets %s: %d buildings, %d crossroads, %d T-junctions"), *GetName(), Buildings.Num(), Area.Crossroads, Area.TJunctions);
}
