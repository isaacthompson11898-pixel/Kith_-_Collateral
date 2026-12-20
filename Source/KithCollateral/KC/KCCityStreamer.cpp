#include "KC/KCCityStreamer.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

AKCCityStreamer::AKCCityStreamer()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
#if WITH_EDITORONLY_DATA
	// It covers the whole planet; it must not stream out with a cell.
	bIsSpatiallyLoaded = false;
#endif
}

TArray<FIntPoint> AKCCityStreamer::TilesAround(const FVector2D& Location, float Radius, float TileSize, const FBox2D& Area)
{
	TArray<FIntPoint> Out;
	const int32 MinX = FMath::FloorToInt((Location.X - Radius) / TileSize), MaxX = FMath::FloorToInt((Location.X + Radius) / TileSize);
	const int32 MinY = FMath::FloorToInt((Location.Y - Radius) / TileSize), MaxY = FMath::FloorToInt((Location.Y + Radius) / TileSize);
	for (int32 X = MinX; X <= MaxX; ++X)
	{
		for (int32 Y = MinY; Y <= MaxY; ++Y)
		{
			const FVector2D Center((X + 0.5f) * TileSize, (Y + 0.5f) * TileSize);
			if (Area.IsInside(Center) && FVector2D::DistSquared(Center, Location) <= FMath::Square(Radius))
			{
				Out.Emplace(X, Y);
			}
		}
	}
	Out.Sort([&Location, TileSize](const FIntPoint& A, const FIntPoint& B)
	{
		return FVector2D::DistSquared((FVector2D(A) + 0.5f) * TileSize, Location) < FVector2D::DistSquared((FVector2D(B) + 0.5f) * TileSize, Location);
	});
	return Out;
}

float AKCCityStreamer::OutskirtsAlpha(float DistanceFromCenter, float CoreRadius, float OutskirtsRadius)
{
	return FMath::SmoothStep(CoreRadius, FMath::Max(OutskirtsRadius, CoreRadius + 1.f), DistanceFromCenter);
}

void AKCCityStreamer::EvaluateFalloff(const FVector2D& Point, float& OutOutskirts, float& OutBuildChance) const
{
	// Noise sampled away from the origin per world seed, so each seed gets its own shape.
	const FVector2D Offset(WorldSeed * 37.17f, WorldSeed * -91.73f);
	const float Outline = FMath::PerlinNoise2D(Point / FMath::Max(1.f, OutlineNoiseSize) + Offset);
	const float Cluster = FMath::PerlinNoise2D(Point / FMath::Max(1.f, ClusterNoiseSize) - Offset);
	// Bending the distance (not the result) moves the whole fade in and out together: lobes and inlets, not holes.
	const float Distance = FVector2D::Distance(Point, CityCenter) * (1.f + OutlineWarp * Outline);
	OutOutskirts = OutskirtsAlpha(Distance, CoreRadius, OutskirtsRadius);
	// Settlements only matter outside the core; inside it every lot is built on.
	const float Settled = FMath::Clamp(1.f + Clustering * 2.f * Cluster, 0.f, 2.f);
	OutBuildChance = FMath::Lerp(1.f, FMath::Clamp(EdgeDensity * Settled, 0.f, 1.f), OutOutskirts);
}

int32 AKCCityStreamer::TileSeed(const FIntPoint& Tile, int32 WorldSeed)
{
	return static_cast<int32>(HashCombine(HashCombine(GetTypeHash(Tile.X), GetTypeHash(Tile.Y)), GetTypeHash(WorldSeed)) & 0x7fffffff);
}

FVector2D AKCCityStreamer::TileCenter(const FIntPoint& Tile) const
{
	return (FVector2D(Tile) + 0.5f) * TileSize;
}

int32 AKCCityStreamer::GetBuildingCount() const
{
	int32 Count = 0;
	for (const UHierarchicalInstancedStaticMeshComponent* Part : InUse)
	{
		Count += Part ? Part->GetInstanceCount() : 0;
	}
	return Count;
}

void AKCCityStreamer::BeginPlay()
{
	Super::BeginPlay();
	// Ground-level hand-built city stays as it is: no streamed lot inside a ground blockout that has buildings.
	// Decks overhead don't exclude the ground under them (their clearance sweep caps buildings below the deck instead).
	for (TActorIterator<AKCCityBlockout> It(GetWorld()); It; ++It)
	{
		if (It->GetBuildingCount() == 0 || FMath::Abs(It->GetActorLocation().Z - GroundZ) > 20000.f)
		{
			continue;
		}
		const FTransform& T = It->GetActorTransform();
		const FVector E(It->AreaExtent, 0.f);
		FBox2D Box(ForceInit);
		for (const FVector& Corner : { FVector(-E.X, -E.Y, 0.f), FVector(E.X, -E.Y, 0.f), FVector(-E.X, E.Y, 0.f), FVector(E.X, E.Y, 0.f) })
		{
			Box += FVector2D(T.TransformPosition(Corner));
		}
		Exclusions.Add(Box);
	}
}

void AKCCityStreamer::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	TArray<FIntPoint> Loaded;
	Tiles.GetKeys(Loaded);
	for (const FIntPoint& Tile : Loaded)
	{
		UnloadTile(Tile);
	}
	Super::EndPlay(EndPlayReason);
}

void AKCCityStreamer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera)
	{
		return;
	}
	// Camera, not pawn: it follows the player on foot and in any ship.
	const FVector View = Camera->GetCameraLocation();
	const float Speed = bHasLastView && DeltaTime > 0.f ? FVector::Dist2D(View, LastViewLocation) / DeltaTime : 0.f;
	LastViewLocation = View;
	bHasLastView = true;
	UpdateAround(View, Speed, TilesPerFrame);
}

void AKCCityStreamer::UpdateAround(const FVector& Location, float Speed, int32 MaxTiles)
{
	const FVector2D Here(Location);
	const float Radius = LoadRadius + Speed * LookAheadSeconds;
	auto NearEnoughToTouch = [this, &Here](const FIntPoint& Tile)
	{
		const FBox2D Box(FVector2D(Tile) * TileSize, (FVector2D(Tile) + 1.f) * TileSize);
		return Box.ComputeSquaredDistanceToPoint(Here) <= FMath::Square(CollisionRadius);
	};

	TArray<FIntPoint> Far;
	for (TPair<FIntPoint, FTile>& Pair : Tiles)
	{
		if (FVector2D::Distance(TileCenter(Pair.Key), Here) > Radius * UnloadMargin)
		{
			Far.Add(Pair.Key);
		}
		else
		{
			SetTileCollision(Pair.Value, NearEnoughToTouch(Pair.Key));
		}
	}
	for (const FIntPoint& Tile : Far)
	{
		UnloadTile(Tile);
	}

	int32 Budget = MaxTiles > 0 ? MaxTiles : MAX_int32;
	for (const FIntPoint& Tile : TilesAround(Here, Radius, TileSize, PlayableArea))
	{
		if (Budget <= 0)
		{
			break;
		}
		if (!Tiles.Contains(Tile))
		{
			LoadTile(Tile);
			SetTileCollision(Tiles[Tile], NearEnoughToTouch(Tile));
			--Budget;
		}
	}
}

bool AKCCityStreamer::IsExcluded(const FBox2D& WorldLot) const
{
	return !PlayableArea.IsInside(WorldLot) || Exclusions.ContainsByPredicate([&WorldLot](const FBox2D& Box) { return Box.Intersect(WorldLot); });
}

EKCDistrict AKCCityStreamer::ChooseDistrict(float Outskirts, float RollUse, float RollMix, const FKCZoning& Zone)
{
	if (Outskirts < Zone.CoreUntil)
	{
		return EKCDistrict::Core;
	}
	if (RollUse < Zone.ParkShare)
	{
		return EKCDistrict::Park;
	}
	if (Outskirts >= Zone.IndustrialFrom)
	{
		// Outer belt: data centres and industry, with thin housing between.
		return RollMix < Zone.DataCenterShare ? EKCDistrict::DataCenter
			: RollMix < Zone.DataCenterShare + Zone.IndustrialShare ? EKCDistrict::Industrial
			: EKCDistrict::Residential;
	}
	// Low city between core and belt.
	if (RollUse < Zone.ParkShare + Zone.ArenaShare)
	{
		return EKCDistrict::Arena;
	}
	return RollMix < Zone.SlumShare ? EKCDistrict::Slum
		: RollMix < Zone.SlumShare + Zone.MarketShare ? EKCDistrict::Market
		: EKCDistrict::Residential;
}

EKCDistrict AKCCityStreamer::DistrictAt(const FVector2D& Point) const
{
	// Voronoi: each district cell has one centre jittered inside its grid square; a point belongs to the nearest centre.
	const float Size = FMath::Max(1000.f, Zoning.DistrictSize);
	const FIntPoint Cell(FMath::FloorToInt(Point.X / Size), FMath::FloorToInt(Point.Y / Size));
	float Best = TNumericLimits<float>::Max();
	FIntPoint BestCell = Cell;
	FVector2D BestCenter = Point;
	for (int32 DX = -1; DX <= 1; ++DX)
	{
		for (int32 DY = -1; DY <= 1; ++DY)
		{
			const FIntPoint C(Cell.X + DX, Cell.Y + DY);
			FRandomStream Jitter(TileSeed(C, WorldSeed + 7));
			const FVector2D Center = (FVector2D(C) + FVector2D(Jitter.FRandRange(0.1f, 0.9f), Jitter.FRandRange(0.1f, 0.9f))) * Size;
			const float D = FVector2D::DistSquared(Center, Point);
			if (D < Best)
			{
				Best = D;
				BestCell = C;
				BestCenter = Center;
			}
		}
	}
	FRandomStream Rolls(TileSeed(BestCell, WorldSeed + 13));
	const float RollUse = Rolls.FRand();
	const float RollMix = Rolls.FRand();
	float Out, Chance;
	EvaluateFalloff(BestCenter, Out, Chance);
	return ChooseDistrict(Out, RollUse, RollMix, Zoning);
}

void AKCCityStreamer::ComposeShape(EKCShape Shape, const FVector2D& PlotSize, float Height, FRandomStream& Stream, TArray<FKCShapePart>& Out)
{
	const FVector2D S = PlotSize;
	auto Add = [&Out](FKCShapePart::EPrimitive Primitive, const FVector2D& Center, const FVector2D& Size, float Z0, float Z1, float Yaw = 0.f)
	{
		FKCShapePart& Part = Out.AddDefaulted_GetRef();
		Part.Primitive = Primitive;
		Part.Center = FVector(Center, (Z0 + Z1) * 0.5f);
		Part.Size = FVector(Size, Z1 - Z0);
		Part.Yaw = Yaw;
	};
	// Mirroring picks which corner / side an L or T opens towards.
	const FVector2D Flip(Stream.FRand() < 0.5f ? -1.f : 1.f, Stream.FRand() < 0.5f ? -1.f : 1.f);
	switch (Shape)
	{
	case EKCShape::Box:
		Add(FKCShapePart::Box, FVector2D::ZeroVector, S, 0.f, Height);
		break;
	case EKCShape::Slab:
	{
		// Thin along the short side, full length along the long side, slid somewhere across the plot.
		const bool bAlongX = S.X >= S.Y;
		const float Thick = (bAlongX ? S.Y : S.X) * Stream.FRandRange(0.3f, 0.45f);
		const float Slide = ((bAlongX ? S.Y : S.X) - Thick) * Stream.FRandRange(-0.5f, 0.5f);
		Add(FKCShapePart::Box, bAlongX ? FVector2D(0.f, Slide) : FVector2D(Slide, 0.f), bAlongX ? FVector2D(S.X, Thick) : FVector2D(Thick, S.Y), 0.f, Height);
		break;
	}
	case EKCShape::LShape:
	{
		const float W = Stream.FRandRange(0.35f, 0.5f);
		// Arm along X on one side, arm along Y up the other edge; the two meet in a corner.
		Add(FKCShapePart::Box, FVector2D(0.f, (-S.Y + S.Y * W) * 0.5f) * Flip, FVector2D(S.X, S.Y * W), 0.f, Height);
		Add(FKCShapePart::Box, FVector2D((-S.X + S.X * W) * 0.5f, S.Y * W * 0.5f) * Flip, FVector2D(S.X * W, S.Y * (1.f - W)), 0.f, Height * Stream.FRandRange(0.6f, 1.f));
		break;
	}
	case EKCShape::TShape:
	{
		const float W = Stream.FRandRange(0.35f, 0.5f);
		Add(FKCShapePart::Box, FVector2D(0.f, (S.Y - S.Y * W) * 0.5f) * Flip, FVector2D(S.X, S.Y * W), 0.f, Height * Stream.FRandRange(0.7f, 1.f));
		Add(FKCShapePart::Box, FVector2D(0.f, -S.Y * W * 0.5f) * Flip, FVector2D(S.X * W, S.Y * (1.f - W)), 0.f, Height);
		break;
	}
	case EKCShape::Triangle:
	{
		// Quarter turns only, so the prism stays inside the plot; on a long plot only the turns that keep it lengthwise.
		const int32 Turn = FMath::IsNearlyEqual(S.X, S.Y, S.GetMax() * 0.1f) ? Stream.RandRange(0, 3) : Stream.RandRange(0, 1) * 2;
		Add(FKCShapePart::Prism, FVector2D::ZeroVector, S, 0.f, Height, Turn * 90.f);
		break;
	}
	case EKCShape::Round:
	{
		const float D = S.GetMin();
		const int32 Tiers = Stream.RandRange(1, 3);
		const float Splits[3][3] = { { 1.f, 1.f, 1.f }, { 0.6f, 1.f, 1.f }, { 0.5f, 0.8f, 1.f } };
		float Z = 0.f;
		for (int32 T = 0; T < Tiers; ++T)
		{
			const float Top = Height * Splits[Tiers - 1][T];
			Add(FKCShapePart::Round, FVector2D::ZeroVector, FVector2D(D * (1.f - 0.2f * T)), Z, Top);
			Z = Top;
		}
		break;
	}
	case EKCShape::PodiumTower:
	{
		const float Podium = FMath::Min(Height * 0.2f, 2500.f);
		Add(FKCShapePart::Box, FVector2D::ZeroVector, S, 0.f, Podium);
		// Tower: a box, round or triangle on part of the podium, set off-centre.
		const EKCShape Towers[3] = { EKCShape::Box, EKCShape::Round, EKCShape::Triangle };
		const FVector2D TowerSize = S * Stream.FRandRange(0.45f, 0.65f);
		const FVector2D Offset = (S - TowerSize) * 0.5f * FVector2D(Stream.FRandRange(-1.f, 1.f), Stream.FRandRange(-1.f, 1.f));
		TArray<FKCShapePart> Tower;
		ComposeShape(Towers[Stream.RandRange(0, 2)], TowerSize, Height - Podium, Stream, Tower);
		for (FKCShapePart& Part : Tower)
		{
			Part.Center += FVector(Offset, Podium);
			Out.Add(Part);
		}
		break;
	}
	case EKCShape::Stepped:
	{
		const float Shrink[3] = { 1.f, 0.78f, 0.58f };
		const float Tops[3] = { 0.45f, 0.75f, 1.f };
		float Z = 0.f;
		for (int32 T = 0; T < 3; ++T)
		{
			Add(FKCShapePart::Box, FVector2D::ZeroVector, S * Shrink[T], Z, Height * Tops[T]);
			Z = Height * Tops[T];
		}
		break;
	}
	}
}

bool AKCCityStreamer::BuildShape(const FBox2D& Plot, const FKCDistrictProfile& Rules, float HeightCap, float MinHeightHere, float Footprint,
	FRandomStream& Picks, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	const int32 Facades = FMath::Min3(BoxPieces.Num(), RoundPieces.Num(), PrismPieces.Num());
	const EKCShape Shape = Rules.Shapes[Picks.RandRange(0, Rules.Shapes.Num() - 1)];
	const int32 Facade = Facades > 0 ? Picks.RandRange(0, Facades - 1) : 0;
	const FVector2D Size = Plot.GetSize() * Footprint;
	const FVector Ground(Plot.GetCenter(), GroundZ);
	const float Limit = FMath::Min(HeightCap, AKCCityBlockout::FreeHeightAt(GetWorld(), Ground, FQuat::Identity, Plot.GetExtent(), HeightCap, this));
	// Mostly mid-rise with the odd tall one, and never thinner than about 1:8.
	const float Height = FMath::Min(FMath::Lerp(MinHeightHere, Limit, FMath::Pow(Picks.FRand(), 1.5f)), Size.GetMin() * 8.f);
	if (Facades == 0 || Height < MinHeightHere || Size.GetMin() < 300.f)
	{
		return false;
	}
	TArray<FKCShapePart> Parts;
	ComposeShape(Shape, Size, Height, Picks, Parts);
	for (const FKCShapePart& Part : Parts)
	{
		UStaticMesh* Mesh = (Part.Primitive == FKCShapePart::Round ? RoundPieces : Part.Primitive == FKCShapePart::Prism ? PrismPieces : BoxPieces)[Facade];
		if (!Mesh)
		{
			continue;
		}
		const FBox Bounds = Mesh->GetBoundingBox();
		// A quarter-turned prism takes the plot's X size along its own Y.
		const bool bSideways = FMath::IsNearlyEqual(FMath::Abs(FMath::Fmod(Part.Yaw, 180.f)), 90.f);
		const FVector Local = bSideways ? FVector(Part.Size.Y, Part.Size.X, Part.Size.Z) : Part.Size;
		const FVector Scale = Local / Bounds.GetSize();
		const FQuat Rot(FVector::UpVector, FMath::DegreesToRadians(Part.Yaw));
		const FVector Location = Ground + Part.Center - Rot.RotateVector(Bounds.GetCenter() * Scale);
		UHierarchicalInstancedStaticMeshComponent*& Component = ByMesh.FindOrAdd(Mesh);
		if (!Component)
		{
			Component = TakeComponent(Mesh);
			Into.Parts.Add(Component);
		}
		Component->AddInstance(FTransform(Rot, Location, Scale), /*bWorldSpace=*/true);
	}
	return true;
}

bool AKCCityStreamer::BuildPlot(const FBox2D& Plot, TConstArrayView<TObjectPtr<UStaticMesh>> Meshes, float HeightCap, float MinHeightHere,
	float Footprint, FRandomStream& Picks, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	const FVector Ground(Plot.GetCenter(), GroundZ);
	const float Free = AKCCityBlockout::FreeHeightAt(GetWorld(), Ground, FQuat::Identity, Plot.GetExtent(), HeightCap, this);
	FTransform PlotRelative;
	const int32 Pick = AKCCityBlockout::FitDetailBuilding(Meshes, Plot.GetSize() * Footprint, Free, MinHeightHere, Picks, PlotRelative);
	if (Pick == INDEX_NONE)
	{
		return false;
	}
	UStaticMesh* Mesh = Meshes[Pick];
	UHierarchicalInstancedStaticMeshComponent*& Part = ByMesh.FindOrAdd(Mesh);
	if (!Part)
	{
		Part = TakeComponent(Mesh);
		Into.Parts.Add(Part);
	}
	Part->AddInstance(PlotRelative * FTransform(Ground), /*bWorldSpace=*/true);
	return true;
}

void AKCCityStreamer::LoadTile(const FIntPoint& Tile)
{
	FTile& Loaded = Tiles.Add(Tile);
	const FVector2D Center = TileCenter(Tile);
	const int32 Seed = TileSeed(Tile, WorldSeed);
	FRandomStream Picks(Seed + 104729);
	// Lots stop half a street short of the tile edge, so neighbouring tiles meet across a full-width street.
	const FVector2D Half(FMath::Max(1000.f, (TileSize - Layout.StreetWidth) * 0.5f));
	TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*> ByMesh;
	FKCDistrictProfile General;
	General.MinHeight = MinHeight;
	General.MaxHeight = MaxHeight;
	for (const FBox2D& Local : AKCCityBlockout::ComputeLots(Half, Layout, Seed))
	{
		const FBox2D Lot(Local.Min + Center, Local.Max + Center);
		const FKCDistrictProfile* Found = Districts.Find(DistrictAt(Lot.GetCenter()));
		const FKCDistrictProfile& Rules = Found ? *Found : General;
		// Metropolis falloff: fewer, lower, smaller buildings away from the centre. Rolled before any skip so a tile's
		// random sequence never depends on what else is in the level.
		float Out, Chance;
		EvaluateFalloff(Lot.GetCenter(), Out, Chance);
		const bool bBuild = Picks.FRand() < Chance * Rules.Density;
		if (!bBuild || !Rules.bBuild || IsExcluded(Lot))
		{
			continue;
		}
		const TConstArrayView<TObjectPtr<UStaticMesh>> Meshes = Rules.Buildings.Num() > 0 ? Rules.Buildings : Buildings;
		const float Cap = FMath::Min(FMath::Lerp(MaxHeight, EdgeMaxHeight, Out), Rules.MaxHeight);
		const float MinHere = FMath::Min(Rules.MinHeight, Cap * 0.5f);
		const float Footprint = FMath::Lerp(1.f, EdgeFootprint, Out) * Rules.Footprint;
		// A plot gets a composed shape (L, T, round, ...) or a pack building, per the district's mix.
		auto Place = [&](const FBox2D& Plot)
		{
			const bool bShape = Rules.ShapeShare > 0.f && Rules.Shapes.Num() > 0 && Picks.FRand() < Rules.ShapeShare;
			if (bShape)
			{
				BuildShape(Plot, Rules, Cap, MinHere, Footprint, Picks, ByMesh, Loaded);
			}
			else
			{
				BuildPlot(Plot, Meshes, Cap, MinHere, Footprint, Picks, ByMesh, Loaded);
			}
		};
		if (Rules.Plots <= 1)
		{
			Place(Lot);
			continue;
		}
		// Split into a grid of small plots with alleys between (slums, markets).
		const FVector2D Step = (Lot.GetSize() + FVector2D(Rules.AlleyWidth)) / Rules.Plots;
		for (int32 X = 0; X < Rules.Plots; ++X)
		{
			for (int32 Y = 0; Y < Rules.Plots; ++Y)
			{
				const FVector2D Min = Lot.Min + Step * FVector2D(X, Y);
				const FBox2D Plot(Min, Min + Step - FVector2D(Rules.AlleyWidth));
				if (Plot.GetSize().GetMin() > 300.f)
				{
					Place(Plot);
				}
			}
		}
	}
}

void AKCCityStreamer::UnloadTile(const FIntPoint& Tile)
{
	FTile Removed;
	if (!Tiles.RemoveAndCopyValue(Tile, Removed))
	{
		return;
	}
	for (UHierarchicalInstancedStaticMeshComponent* Part : Removed.Parts)
	{
		Part->ClearInstances();
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		InUse.Remove(Part);
		Pool.FindOrAdd(Part->GetStaticMesh()).Spare.Add(Part);
	}
}

void AKCCityStreamer::SetTileCollision(FTile& Tile, bool bEnable)
{
	if (Tile.bCollision == bEnable)
	{
		return;
	}
	Tile.bCollision = bEnable;
	for (UHierarchicalInstancedStaticMeshComponent* Part : Tile.Parts)
	{
		Part->SetCollisionEnabled(bEnable ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
}

UHierarchicalInstancedStaticMeshComponent* AKCCityStreamer::TakeComponent(UStaticMesh* Mesh)
{
	FKCStreamerPool* Spares = Pool.Find(Mesh);
	UHierarchicalInstancedStaticMeshComponent* Part = Spares && Spares->Spare.Num() > 0 ? Spares->Spare.Pop() : nullptr;
	if (!Part)
	{
		Part = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Part->SetupAttachment(RootComponent);
		// Static like the rest of the city, so the mesh must be set before registering: a registered static
		// component refuses mesh changes during play.
		Part->SetMobility(EComponentMobility::Static);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->RegisterComponent();
	}
	InUse.Add(Part);
	return Part;
}
