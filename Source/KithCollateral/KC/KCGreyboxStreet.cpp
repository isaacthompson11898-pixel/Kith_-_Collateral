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

	// Ground under the street and the deepest plots, just below the buildings' own floors.
	const float HalfStreet = Profile.StreetWidth * 0.5f;
	const float GroundWidth = Profile.StreetWidth + Profile.Depth.High * 2.f;
	const float GroundThickness = 50.f;
	Ground->SetRelativeScale3D(FVector(StreetLength, GroundWidth, GroundThickness) / 100.f); // engine cube is 100 cm
	Ground->SetRelativeLocation(FVector(StreetLength * 0.5f, 0.f, -GroundThickness * 0.5f - 1.f));

	const TArray<FKCStreetPlot> Plots = FKCStreetGenerator::Generate(Profile, StreetLength, Seed);
	for (const FKCStreetPlot& Plot : Plots)
	{
		// A building's front wall is its local Y = 0, facing -Y. The far side of the street is turned round to face it.
		const FVector Corner = Plot.bRightSide ? FVector(Plot.Start, HalfStreet, 0.f) : FVector(Plot.Start + Plot.Frontage, -HalfStreet, 0.f);
		const FTransform Local(FRotator(0.f, Plot.bRightSide ? 0.f : 180.f, 0.f), Corner);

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
		Building->FacadeParams = FacadeParams;
		Building->FacadeParams.MaxSignReach = FMath::Min(FacadeParams.MaxSignReach, Profile.StreetWidth * Profile.SignReachShare);
		Building->FinishSpawning(Where);
		Building->BuildInterior();
		Buildings.Add(Building);
	}
	UE_LOG(LogTemp, Log, TEXT("Street %s: %d buildings along %.0f m"), *GetName(), Buildings.Num(), StreetLength / 100.f);
}
