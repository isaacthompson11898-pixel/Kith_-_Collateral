#include "KC/KCCityBlockout.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

AKCCityBlockout::AKCCityBlockout()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
#if WITH_EDITORONLY_DATA
	// Areas are huge (a whole deck); stream them with the level as a whole rather than by cell.
	bIsSpatiallyLoaded = false;
#endif
}

namespace
{
	/** Splits a block into Count lots, cutting the longer side each time. */
	void SplitBlock(const FBox2D& Block, int32 Count, FRandomStream& Stream, TArray<FBox2D>& Out)
	{
		if (Count <= 1)
		{
			Out.Add(Block);
			return;
		}
		const FVector2D Size = Block.GetSize();
		const float Cut = Stream.FRandRange(0.4f, 0.6f);
		FBox2D A = Block, B = Block;
		if (Size.X >= Size.Y)
		{
			A.Max.X = B.Min.X = Block.Min.X + Size.X * Cut;
		}
		else
		{
			A.Max.Y = B.Min.Y = Block.Min.Y + Size.Y * Cut;
		}
		const int32 CountA = Count / 2 + (Count % 2);
		SplitBlock(A, CountA, Stream, Out);
		SplitBlock(B, Count - CountA, Stream, Out);
	}

	/** Walks one axis in blocks of random size separated by streets; returns [start,end] spans. */
	TArray<FVector2D> BlockSpans(float Extent, const FKCBlockoutLayout& Layout, FRandomStream& Stream)
	{
		TArray<FVector2D> Spans;
		float Start = -Extent;
		while (Start < Extent)
		{
			const float End = FMath::Min(Start + Stream.FRandRange(Layout.MinBlockSize, Layout.MaxBlockSize), Extent);
			// A sliver left at the edge isn't worth a block.
			if (End - Start >= Layout.MinBlockSize * 0.5f)
			{
				Spans.Add(FVector2D(Start, End));
			}
			Start = End + Layout.StreetWidth;
		}
		return Spans;
	}
}

TArray<FBox2D> AKCCityBlockout::ComputeLots(const FVector2D& InAreaExtent, const FKCBlockoutLayout& InLayout, int32 InSeed)
{
	FRandomStream Stream(InSeed);
	TArray<FBox2D> Lots;
	const TArray<FVector2D> Columns = BlockSpans(InAreaExtent.X, InLayout, Stream);
	const TArray<FVector2D> Rows = BlockSpans(InAreaExtent.Y, InLayout, Stream);
	const float MinLot = InLayout.Pavement * 2.f + 500.f;
	for (const FVector2D& Col : Columns)
	{
		for (const FVector2D& Row : Rows)
		{
			if (Stream.FRand() < InLayout.PlazaChance)
			{
				continue;
			}
			TArray<FBox2D> BlockLots;
			SplitBlock(FBox2D(FVector2D(Col.X, Row.X), FVector2D(Col.Y, Row.Y)), Stream.RandRange(1, InLayout.MaxLotsPerBlock), Stream, BlockLots);
			for (FBox2D Lot : BlockLots)
			{
				Lot = Lot.ExpandBy(-InLayout.Pavement);
				const FVector2D Size = Lot.GetSize();
				if (Size.X >= MinLot && Size.Y >= MinLot)
				{
					Lots.Add(Lot);
				}
			}
		}
	}
	return Lots;
}

UHierarchicalInstancedStaticMeshComponent* AKCCityBlockout::GetBand(int32 Index)
{
	while (Bands.Num() <= Index)
	{
		UHierarchicalInstancedStaticMeshComponent* Band = NewObject<UHierarchicalInstancedStaticMeshComponent>(
			this, *FString::Printf(TEXT("Band%d"), Bands.Num()), RF_Transactional);
		Band->SetupAttachment(RootComponent);
		Band->SetMobility(EComponentMobility::Static);
		Band->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Band->RegisterComponent();
		AddInstanceComponent(Band);
		Bands.Add(Band);
	}
	UHierarchicalInstancedStaticMeshComponent* Band = Bands[Index];
	Band->SetStaticMesh(BuildingMesh);
	if (Materials.IsValidIndex(Index) && Materials[Index])
	{
		Band->SetMaterial(0, Materials[Index]);
	}
	return Band;
}

int32 AKCCityBlockout::GetBuildingCount() const
{
	int32 Count = 0;
	for (const UHierarchicalInstancedStaticMeshComponent* Band : Bands)
	{
		Count += Band ? Band->GetInstanceCount() : 0;
	}
	return Count;
}

void AKCCityBlockout::Clear()
{
	Modify();
	for (UHierarchicalInstancedStaticMeshComponent* Band : Bands)
	{
		if (Band)
		{
			Band->Modify();
			Band->ClearInstances();
		}
	}
}

bool AKCCityBlockout::FindGround(const FVector& WorldXY, float& OutZ) const
{
	const float RefZ = GetActorLocation().Z;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KCBlockoutGround), true, this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(WorldXY.X, WorldXY.Y, RefZ + GroundSearchUp),
		FVector(WorldXY.X, WorldXY.Y, RefZ - GroundSearchDown), ECC_Visibility, Params))
	{
		OutZ = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}

float AKCCityBlockout::FreeHeightAbove(const FBox2D& LocalLot, float GroundZ, float WantHeight) const
{
	// Sweep a thin slab the size of the lot upward: something already standing here, or a deck overhead, limits the height.
	const FTransform& T = GetActorTransform();
	const FVector2D Center2D = LocalLot.GetCenter();
	const FVector Center = T.TransformPosition(FVector(Center2D, 0.f));
	const FVector Start(Center.X, Center.Y, GroundZ + 100.f);
	const FVector Extent(LocalLot.GetExtent(), 50.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KCBlockoutClearance), false, this);
	FHitResult Hit;
	if (!GetWorld()->SweepSingleByChannel(Hit, Start, Start + FVector(0.f, 0.f, WantHeight), T.GetRotation(), ECC_WorldStatic,
		FCollisionShape::MakeBox(Extent), Params))
	{
		return WantHeight;
	}
	// Starting inside something means the lot is already built on.
	return Hit.bStartPenetrating ? 0.f : FMath::Max(0.f, Hit.Distance - 300.f);
}

void AKCCityBlockout::Regenerate()
{
	if (!BuildingMesh || !GetWorld())
	{
		return;
	}
	Clear();

	const FTransform& T = GetActorTransform();
	const FBox MeshBox = BuildingMesh->GetBoundingBox();
	const FVector MeshSize = MeshBox.GetSize();
	const int32 NumBands = FMath::Max(1, Materials.Num());
	FRandomStream Heights(Seed + 7919);

	for (const FBox2D& Lot : ComputeLots(AreaExtent, Layout, Seed))
	{
		// Ground at the lot's centre and inset corners; skip lots off the edge or on steep ground.
		const FVector2D Inset = Lot.GetExtent() * 0.8f;
		const FVector2D C = Lot.GetCenter();
		const FVector2D Probes[5] = { C, C + Inset, C - Inset, C + FVector2D(Inset.X, -Inset.Y), C + FVector2D(-Inset.X, Inset.Y) };
		float MinZ = TNumericLimits<float>::Max(), MaxZ = TNumericLimits<float>::Lowest();
		bool bAllGround = true;
		for (const FVector2D& P : Probes)
		{
			float Z;
			if (!FindGround(T.TransformPosition(FVector(P, 0.f)), Z))
			{
				bAllGround = false;
				break;
			}
			MinZ = FMath::Min(MinZ, Z);
			MaxZ = FMath::Max(MaxZ, Z);
		}
		if (!bAllGround || MaxZ - MinZ > MaxGroundStep)
		{
			continue;
		}

		// Mostly mid-rise with the odd tower.
		const float Want = FMath::Lerp(MinHeight, MaxHeight, FMath::Pow(Heights.FRand(), 1.8f));
		const float Height = FMath::Min(Want, FreeHeightAbove(Lot, MaxZ, Want));
		if (Height < MinHeight)
		{
			continue;
		}

		// Box from 1 m below the lowest ground to Height above the highest, in actor yaw; works for any cube pivot.
		const FVector TargetSize(Lot.GetSize(), (MaxZ - MinZ) + Height + 100.f);
		const FVector Scale = TargetSize / MeshSize;
		const FVector LocalMin(Lot.Min, 0.f);
		const FVector WorldMinXY = T.TransformPosition(LocalMin);
		const FQuat Rot = T.GetRotation();
		const FVector Location = FVector(WorldMinXY.X, WorldMinXY.Y, MinZ - 100.f) - Rot.RotateVector(MeshBox.Min * Scale);
		const int32 Band = FMath::Clamp(FMath::FloorToInt((Height - MinHeight) / FMath::Max(1.f, MaxHeight - MinHeight) * NumBands), 0, NumBands - 1);
		GetBand(Band)->AddInstance(FTransform(Rot, Location, Scale), /*bWorldSpace=*/true);
	}
}
