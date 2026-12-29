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

namespace
{
	UHierarchicalInstancedStaticMeshComponent* MakeBand(AActor* Owner, const FString& Name)
	{
		UHierarchicalInstancedStaticMeshComponent* Band = NewObject<UHierarchicalInstancedStaticMeshComponent>(Owner, *Name, RF_Transactional);
		Band->SetupAttachment(Owner->GetRootComponent());
		Band->SetMobility(EComponentMobility::Static);
		Band->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Band->RegisterComponent();
		Owner->AddInstanceComponent(Band);
		return Band;
	}
}

UHierarchicalInstancedStaticMeshComponent* AKCCityBlockout::GetBand(int32 Index)
{
	while (Bands.Num() <= Index)
	{
		Bands.Add(MakeBand(this, FString::Printf(TEXT("Band%d"), Bands.Num())));
	}
	UHierarchicalInstancedStaticMeshComponent* Band = Bands[Index];
	Band->SetStaticMesh(BuildingMesh);
	if (Materials.IsValidIndex(Index) && Materials[Index])
	{
		Band->SetMaterial(0, Materials[Index]);
	}
	return Band;
}

UHierarchicalInstancedStaticMeshComponent* AKCCityBlockout::GetDetailBand(int32 Index)
{
	while (DetailBands.Num() <= Index)
	{
		DetailBands.Add(MakeBand(this, FString::Printf(TEXT("Detail%d"), DetailBands.Num())));
	}
	UHierarchicalInstancedStaticMeshComponent* Band = DetailBands[Index];
	Band->SetStaticMesh(DetailBuildings[Index]);
	return Band;
}

int32 AKCCityBlockout::GetBuildingCount() const
{
	int32 Count = 0;
	for (const TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>* List : { &Bands, &DetailBands })
	{
		for (const UHierarchicalInstancedStaticMeshComponent* Band : *List)
		{
			Count += Band ? Band->GetInstanceCount() : 0;
		}
	}
	return Count;
}

void AKCCityBlockout::Clear()
{
	Modify();
	for (TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>* List : { &Bands, &DetailBands })
	{
		for (UHierarchicalInstancedStaticMeshComponent* Band : *List)
		{
			if (Band)
			{
				Band->Modify();
				Band->ClearInstances();
			}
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

float AKCCityBlockout::FreeHeightAt(const UWorld* World, const FVector& GroundCenter, const FQuat& Rotation, const FVector2D& HalfExtent,
	float WantHeight, const AActor* Ignore)
{
	// Sweep a thin slab the size of the lot upward: something already standing here, or a deck overhead, limits the height.
	const FVector Start = GroundCenter + FVector(0.f, 0.f, 100.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KCBlockoutClearance), false, Ignore);
	// Only the level's fixed geometry: a ship or car passing overhead mustn't change what gets built.
	Params.MobilityType = EQueryMobilityType::Static;
	FHitResult Hit;
	if (!World->SweepSingleByChannel(Hit, Start, Start + FVector(0.f, 0.f, WantHeight), Rotation, ECC_WorldStatic,
		FCollisionShape::MakeBox(FVector(HalfExtent, 50.f)), Params))
	{
		return WantHeight;
	}
	// Starting inside something means the lot is already built on.
	return Hit.bStartPenetrating ? 0.f : FMath::Max(0.f, Hit.Distance - 300.f);
}

float AKCCityBlockout::FreeHeightAbove(const FBox2D& LocalLot, float GroundZ, float WantHeight) const
{
	const FTransform& T = GetActorTransform();
	const FVector Center = T.TransformPosition(FVector(LocalLot.GetCenter(), 0.f));
	return FreeHeightAt(GetWorld(), FVector(Center.X, Center.Y, GroundZ), T.GetRotation(), LocalLot.GetExtent(), WantHeight, this);
}

int32 AKCCityBlockout::FitDetailBuilding(TConstArrayView<TObjectPtr<UStaticMesh>> Meshes, const FVector2D& LotSize, float FreeHeight,
	float MinHeight, FRandomStream& Stream, FTransform& OutLotRelative)
{
	struct FCandidate { int32 Index; bool bTurn; float Scale; float Fill; float Height; };
	TArray<FCandidate> Fits;
	FCandidate Best{ INDEX_NONE, false, 0.f, 0.f, 0.f };
	for (int32 i = 0; i < Meshes.Num(); ++i)
	{
		if (!Meshes[i])
		{
			continue;
		}
		const FVector Size = Meshes[i]->GetBoundingBox().GetSize();
		for (const bool bTurn : { false, true })
		{
			const FVector2D Foot = bTurn ? FVector2D(Size.Y, Size.X) : FVector2D(Size.X, Size.Y);
			const float Scale = FMath::Min(LotSize.X / Foot.X, LotSize.Y / Foot.Y);
			const FCandidate Cand{ i, bTurn, Scale, Scale * Scale * Foot.X * Foot.Y / (LotSize.X * LotSize.Y), Size.Z * Scale };
			if (Cand.Fill > Best.Fill)
			{
				Best = Cand;
			}
			if (Cand.Height >= MinHeight && Cand.Height <= FreeHeight)
			{
				Fits.Add(Cand);
			}
		}
	}
	FCandidate Chosen = Best;
	if (Fits.Num() > 0)
	{
		Fits.Sort([](const FCandidate& L, const FCandidate& R) { return L.Fill > R.Fill; });
		// Variety: any of the fits within reach of the best fill.
		int32 Good = 1;
		while (Good < Fits.Num() && Fits[Good].Fill >= Fits[0].Fill * 0.6f)
		{
			++Good;
		}
		Chosen = Fits[Stream.RandRange(0, Good - 1)];
	}
	const float H = FMath::Min(Chosen.Height, FreeHeight);
	if (Chosen.Index == INDEX_NONE || H < MinHeight)
	{
		return INDEX_NONE;
	}
	const FBox Box = Meshes[Chosen.Index]->GetBoundingBox();
	const FVector Scale(Chosen.Scale, Chosen.Scale, Chosen.Scale * H / Chosen.Height);
	const FQuat Turn = Chosen.bTurn ? FQuat(FVector::UpVector, UE_HALF_PI) : FQuat::Identity;
	const FVector Pivot(Box.GetCenter().X, Box.GetCenter().Y, Box.Min.Z);
	OutLotRelative = FTransform(Turn, -Turn.RotateVector(Pivot * Scale), Scale);
	return Chosen.Index;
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
	FRandomStream Picks(Seed + 104729);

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

		// A finished building on some lots (see FitDetailBuilding); based on the lowest ground under the lot, a ground
		// step is covered by the building's own base.
		if (DetailBuildings.Num() > 0 && Picks.FRand() < DetailBuildingChance)
		{
			const float Free = FMath::Min(MaxHeight * 2.f, FreeHeightAbove(Lot, MaxZ, MaxHeight * 2.f));
			FTransform LotRelative;
			const int32 Pick = FitDetailBuilding(DetailBuildings, Lot.GetSize(), Free, MinHeight, Picks, LotRelative);
			if (Pick != INDEX_NONE)
			{
				const FVector CenterW = T.TransformPosition(FVector(C, 0.f));
				GetDetailBand(Pick)->AddInstance(LotRelative * FTransform(T.GetRotation(), FVector(CenterW.X, CenterW.Y, MinZ)), /*bWorldSpace=*/true);
				continue;
			}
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
