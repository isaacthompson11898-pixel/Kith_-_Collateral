#include "KC/KCFarSkyline.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "KC/KCCityStreamer.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"

AKCFarSkyline::AKCFarSkyline()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
	Towers = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Towers"));
	Towers->SetupAttachment(RootComponent);
	// Movable: filled in play, and a registered static component refuses a mesh change then.
	Towers->SetMobility(EComponentMobility::Movable);
	// Scenery on the horizon: never touched, never casting.
	Towers->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Towers->SetCastShadow(false);
#if WITH_EDITORONLY_DATA
	// It covers the whole planet; it must not stream out with a cell.
	bIsSpatiallyLoaded = false;
#endif
}

void AKCFarSkyline::TowersForCell(const FBox2D& Cell, int32 Seed, float Chance, float MinH, float MaxH, float GroundZ, float FootprintShare,
	TArray<FBox>& Out)
{
	FRandomStream Stream(Seed);
	const FVector2D Quarter = Cell.GetSize() * 0.5f;
	for (int32 Q = 0; Q < 4; ++Q)
	{
		// Every roll drawn in a fixed order, so a cell is the same every time whatever was kept.
		const bool bKeep = Stream.FRand() < Chance;
		const FVector2D Size = Quarter * FootprintShare * Stream.FRandRange(0.6f, 1.f);
		const FVector2D Slack = Quarter - Size;
		const FVector2D Min = Cell.Min + Quarter * FVector2D(Q % 2, Q / 2) + Slack * FVector2D(Stream.FRand(), Stream.FRand());
		// Mostly mid-rise with the odd tall one.
		const float Height = FMath::Lerp(MinH, MaxH, FMath::Pow(Stream.FRand(), 1.6f));
		if (bKeep && MaxH > 0.f)
		{
			Out.Emplace(FVector(Min, GroundZ), FVector(Min + Size, GroundZ + Height));
		}
	}
}

int32 AKCFarSkyline::GetTowerCount() const
{
	return Towers->GetInstanceCount();
}

void AKCFarSkyline::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// After every BeginPlay, so the streamer has taken its tuning.
	if (!bBuilt)
	{
		Build();
		SetActorTickEnabled(false);
	}
}

void AKCFarSkyline::Build()
{
	bBuilt = true;
	if (!Streamer)
	{
		for (TActorIterator<AKCCityStreamer> It(GetWorld()); It; ++It)
		{
			Streamer = *It;
			break;
		}
	}
	if (!Streamer || !TowerMesh)
	{
		return;
	}
	Towers->ClearInstances();
	Towers->SetStaticMesh(TowerMesh);
	if (TowerMaterial)
	{
		Towers->SetMaterial(0, TowerMaterial);
	}
	if (CityParameters)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, CityParameters, TEXT("FarNear"), NearRadius > 0.f ? NearRadius : Streamer->LoadRadius);
	}

	const FBox2D Area = Streamer->PlayableArea;
	const FBox MeshBox = TowerMesh->GetBoundingBox();
	TArray<FTransform> Instances;
	TArray<FBox> Boxes;
	for (int32 X = FMath::FloorToInt(Area.Min.X / CellSize); X * CellSize < Area.Max.X; ++X)
	{
		for (int32 Y = FMath::FloorToInt(Area.Min.Y / CellSize); Y * CellSize < Area.Max.Y; ++Y)
		{
			const FBox2D Cell(FVector2D(X, Y) * CellSize, FVector2D(X + 1, Y + 1) * CellSize);
			const FVector2D Mid = Cell.GetCenter();
			const FKCDistrictCell District = Streamer->CellAt(Mid);
			// What stands tallest here: the terrace top if there is one, else the ground district.
			const EKCDistrict Kind = District.bTerrace ? District.Top : District.Ground;
			if (Kind == EKCDistrict::Park || Kind == EKCDistrict::Arena)
			{
				continue;
			}
			float Out, Chance;
			Streamer->EvaluateFalloff(Mid, Out, Chance);
			float MaxH = FMath::Lerp(Streamer->MaxHeight, Streamer->EdgeMaxHeight, Out);
			if (const FKCDistrictProfile* Rules = Streamer->Districts.Find(Kind))
			{
				MaxH = FMath::Min(MaxH, Rules->MaxHeight);
				Chance *= Rules->Density;
			}
			// A terrace's top district stands on its deck.
			const float Base = Streamer->GroundZ + (District.bTerrace ? District.DeckHeight : 0.f);
			Boxes.Reset();
			TowersForCell(Cell, AKCCityStreamer::TileSeed(FIntPoint(X, Y), Streamer->WorldSeed + 31), Chance, FMath::Min(1200.f, MaxH * 0.5f), MaxH,
				Base, FootprintShare, Boxes);
			for (const FBox& B : Boxes)
			{
				const FVector Scale = B.GetSize() / MeshBox.GetSize();
				Instances.Emplace(FQuat::Identity, B.GetCenter() - MeshBox.GetCenter() * Scale, Scale);
			}
		}
	}
	Towers->AddInstances(Instances, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/true);
	UE_LOG(LogTemp, Display, TEXT("KC far skyline: %d stand-in towers"), Instances.Num());
}
