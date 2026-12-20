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

FKCDistrictCell AKCCityStreamer::CellAt(const FVector2D& Point) const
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
	// Rolls are drawn in a fixed order; new ones go last so existing districts keep their types.
	FRandomStream Rolls(TileSeed(BestCell, WorldSeed + 13));
	const float RollUse = Rolls.FRand();
	const float RollMix = Rolls.FRand();
	const float RollTerrace = Rolls.FRand();
	const float RollTop = Rolls.FRand();
	const float RollDeck = Rolls.FRand();
	float Out, Chance;
	EvaluateFalloff(BestCenter, Out, Chance);
	return ChooseCell(Out, FVector2D::Distance(BestCenter, CityCenter), RollUse, RollMix, RollTerrace, RollTop, RollDeck, Zoning);
}

FKCDistrictCell AKCCityStreamer::ChooseCell(float Outskirts, float DistanceFromCenter, float RollUse, float RollMix, float RollTerrace,
	float RollTop, float RollDeck, const FKCZoning& Zone)
{
	FKCDistrictCell Cell;
	Cell.Ground = ChooseDistrict(Outskirts, RollUse, RollMix, Zone);
	// Terraces rise over housing, slums and markets (never the core, parks, arenas or industry), most of them next to
	// the core, thinning out to none at TerraceFadeEnd.
	const bool bEligible = Outskirts >= Zone.CoreUntil
		&& (Cell.Ground == EKCDistrict::Residential || Cell.Ground == EKCDistrict::Slum || Cell.Ground == EKCDistrict::Market);
	const float Share = Zone.TerraceShare * (1.f - FMath::SmoothStep(Zone.TerraceFadeStart, FMath::Max(Zone.TerraceFadeEnd, Zone.TerraceFadeStart + 1.f), DistanceFromCenter));
	if (!bEligible || RollTerrace >= Share)
	{
		return Cell;
	}
	Cell.bTerrace = true;
	Cell.Ground = EKCDistrict::Undercity;
	Cell.DeckHeight = FMath::Lerp(Zone.TerraceMinHeight, Zone.TerraceMaxHeight, RollDeck);
	float Edge = Zone.TopTowerShare;
	if (RollTop < Edge)
	{
		Cell.Top = EKCDistrict::Core;
	}
	else if (RollTop < (Edge += Zone.TopParkShare))
	{
		Cell.Top = EKCDistrict::Park;
	}
	else if (RollTop < (Edge += Zone.TopArenaShare))
	{
		Cell.Top = EKCDistrict::Arena;
	}
	else if (RollTop < (Edge += Zone.TopMarketShare))
	{
		Cell.Top = EKCDistrict::Market;
	}
	else if (RollTop < (Edge += Zone.TopIndustrialShare))
	{
		Cell.Top = EKCDistrict::Industrial;
	}
	else
	{
		Cell.Top = EKCDistrict::Residential;
	}
	return Cell;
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

void AKCCityStreamer::ComposeRamp(const FVector2D& PlotSize, float Rise, float MaxSlope, TArray<FKCShapePart>& Out)
{
	const float Lane = 400.f, Gap = 100.f, Landing = 400.f, Thick = 50.f;
	// Work along the plot's long side; turn the result if that's Y.
	const bool bAlongY = PlotSize.Y > PlotSize.X;
	const FVector2D Local = bAlongY ? FVector2D(PlotSize.Y, PlotSize.X) : PlotSize;
	const float Run = Local.X - 2.f * Landing;
	if (Run < 500.f || Local.Y < 2.f * Lane + Gap || Rise <= 0.f)
	{
		return;
	}
	const int32 Flights = FMath::Max(1, FMath::CeilToInt(Rise / (Run * FMath::Tan(FMath::DegreesToRadians(MaxSlope)))));
	const float Step = Rise / Flights;
	const float Slope = FMath::RadiansToDegrees(FMath::Atan2(Step, Run));
	const float Length = FMath::Sqrt(FMath::Square(Run) + FMath::Square(Step));
	const float LaneY = (Lane + Gap) * 0.5f;
	TArray<FKCShapePart> Parts;
	auto Add = [&Parts](const FVector& Center, const FVector& Size, float Yaw, float Pitch)
	{
		FKCShapePart& Part = Parts.AddDefaulted_GetRef();
		Part.Center = Center;
		Part.Size = Size;
		Part.Yaw = Yaw;
		Part.Pitch = Pitch;
	};
	for (int32 F = 0; F < Flights; ++F)
	{
		// Even flights climb towards +X on one lane, odd ones back towards -X on the other.
		const float Dir = F % 2 == 0 ? 1.f : -1.f;
		const float Y = F % 2 == 0 ? -LaneY : LaneY;
		const FQuat Rot = FRotator(Slope, Dir > 0.f ? 0.f : 180.f, 0.f).Quaternion();
		const FVector SurfaceMid(0.f, Y, Step * (F + 0.5f));
		Add(SurfaceMid - Rot.GetUpVector() * Thick * 0.5f, FVector(Length, Lane, Thick), Dir > 0.f ? 0.f : 180.f, Slope);
		// Landing at the end this flight reaches, across both lanes; the last one runs out to the plot edge.
		const float Top = Step * (F + 1);
		const bool bLast = F == Flights - 1;
		const float LandLength = bLast ? Local.X * 0.5f - Run * 0.5f : Landing;
		Add(FVector(Dir * (Run * 0.5f + LandLength * 0.5f), 0.f, Top - Thick * 0.5f), FVector(LandLength, 2.f * Lane + Gap, Thick), 0.f, 0.f);
	}
	for (FKCShapePart& Part : Parts)
	{
		if (bAlongY)
		{
			// Quarter turn: X -> Y. Boxes keep their own axes and turn with Yaw.
			Part.Center = FVector(-Part.Center.Y, Part.Center.X, Part.Center.Z);
			Part.Yaw += 90.f;
		}
		Out.Add(Part);
	}
}

bool AKCCityStreamer::BuildShape(const FBox2D& Plot, float BaseZ, const FKCDistrictProfile& Rules, float HeightCap, float MinHeightHere, float Footprint,
	FRandomStream& Picks, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	const int32 Facades = FMath::Min3(BoxPieces.Num(), RoundPieces.Num(), PrismPieces.Num());
	const EKCShape Shape = Rules.Shapes[Picks.RandRange(0, Rules.Shapes.Num() - 1)];
	const int32 Facade = Facades > 0 ? Picks.RandRange(0, Facades - 1) : 0;
	const FVector2D Size = Plot.GetSize() * Footprint;
	const FVector Ground(Plot.GetCenter(), BaseZ);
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
		const FQuat Rot = FRotator(Part.Pitch, Part.Yaw, 0.f).Quaternion();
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

bool AKCCityStreamer::BuildPlot(const FBox2D& Plot, float BaseZ, TConstArrayView<TObjectPtr<UStaticMesh>> Meshes, float HeightCap, float MinHeightHere,
	float Footprint, FRandomStream& Picks, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	const FVector Ground(Plot.GetCenter(), BaseZ);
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

FBox2D AKCCityStreamer::ClipToMainStreets(const FBox2D& Box, const FKCZoning& Zone)
{
	if (Zone.MainStreetSpacing <= 0.f || Zone.MainStreetWidth <= 0.f)
	{
		return Box;
	}
	FBox2D Out = Box;
	const float Half = Zone.MainStreetWidth * 0.5f;
	// Per axis: the corridor lines next to the box; each one cuts back the side that reaches into it.
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		const float Lo = Box.Min[Axis], Hi = Box.Max[Axis], Mid = (Lo + Hi) * 0.5f;
		for (int32 K = FMath::FloorToInt((Lo - Half) / Zone.MainStreetSpacing); K <= FMath::CeilToInt((Hi + Half) / Zone.MainStreetSpacing); ++K)
		{
			const float Line = K * Zone.MainStreetSpacing;
			if (Line - Half >= Hi || Line + Half <= Lo)
			{
				continue;
			}
			if (Line <= Mid)
			{
				Out.Min[Axis] = FMath::Max(Out.Min[Axis], Line + Half);
			}
			else
			{
				Out.Max[Axis] = FMath::Min(Out.Max[Axis], Line - Half);
			}
		}
	}
	if (Out.Min.X >= Out.Max.X || Out.Min.Y >= Out.Max.Y)
	{
		return FBox2D(ForceInit);
	}
	return Out;
}

void AKCCityStreamer::PlaceParts(TConstArrayView<FKCShapePart> Parts, const FVector& Origin, UStaticMesh* Mesh,
	TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	if (!Mesh)
	{
		return;
	}
	const FBox Bounds = Mesh->GetBoundingBox();
	UHierarchicalInstancedStaticMeshComponent*& Component = ByMesh.FindOrAdd(Mesh);
	if (!Component)
	{
		Component = TakeComponent(Mesh);
		Into.Parts.Add(Component);
	}
	for (const FKCShapePart& Part : Parts)
	{
		const FVector Scale = Part.Size / Bounds.GetSize();
		const FQuat Rot = FRotator(Part.Pitch, Part.Yaw, 0.f).Quaternion();
		Component->AddInstance(FTransform(Rot, Origin + Part.Center - Rot.RotateVector(Bounds.GetCenter() * Scale), Scale), /*bWorldSpace=*/true);
	}
}

void AKCCityStreamer::AddBox(UStaticMesh* Mesh, const FBox& World, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	if (!Mesh)
	{
		return;
	}
	const FBox Bounds = Mesh->GetBoundingBox();
	const FVector Scale = World.GetSize() / Bounds.GetSize();
	UHierarchicalInstancedStaticMeshComponent*& Component = ByMesh.FindOrAdd(Mesh);
	if (!Component)
	{
		Component = TakeComponent(Mesh);
		Into.Parts.Add(Component);
	}
	Component->AddInstance(FTransform(FQuat::Identity, World.GetCenter() - Bounds.GetCenter() * Scale, Scale), /*bWorldSpace=*/true);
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
	auto RulesFor = [this, &General](EKCDistrict District) -> const FKCDistrictProfile&
	{
		const FKCDistrictProfile* Found = Districts.Find(District);
		return Found ? *Found : General;
	};
	UStaticMesh* Deck = DeckPiece ? DeckPiece.Get() : BoxPieces.Num() > 0 ? BoxPieces[0].Get() : nullptr;

	// Builds one layer of a lot (split into plots if the district says so) on BaseZ; returns how many buildings went up.
	auto BuildLayer = [&](const FBox2D& Lot, const FKCDistrictProfile& Rules, float BaseZ, float Cap, float Out, bool bSplit)
	{
		const TConstArrayView<TObjectPtr<UStaticMesh>> Meshes = Rules.Buildings.Num() > 0 ? Rules.Buildings : Buildings;
		const float MinHere = FMath::Max(FMath::Min(Rules.MinHeight, Cap * 0.5f), Rules.MinFill * Cap);
		const float Footprint = FMath::Lerp(1.f, EdgeFootprint, Out) * Rules.Footprint;
		int32 Built = 0;
		// A plot gets a composed shape (L, T, round, ...) or a pack building, per the district's mix.
		auto Place = [&](const FBox2D& Plot)
		{
			const bool bShape = Rules.ShapeShare > 0.f && Rules.Shapes.Num() > 0 && Picks.FRand() < Rules.ShapeShare;
			Built += bShape ? BuildShape(Plot, BaseZ, Rules, Cap, MinHere, Footprint, Picks, ByMesh, Loaded)
				: BuildPlot(Plot, BaseZ, Meshes, Cap, MinHere, Footprint, Picks, ByMesh, Loaded);
		};
		if (!bSplit || Rules.Plots <= 1)
		{
			Place(Lot);
			return Built;
		}
		// Split into a grid of small plots with alleys between (slums, markets, the undercity).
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
		return Built;
	};

	for (const FBox2D& Local : AKCCityBlockout::ComputeLots(Half, Layout, Seed))
	{
		const FBox2D Unclipped(Local.Min + Center, Local.Max + Center);
		const FKCDistrictCell Cell = CellAt(Unclipped.GetCenter());
		const FKCDistrictProfile& Rules = RulesFor(Cell.Ground);
		// Metropolis falloff: fewer, lower, smaller buildings away from the centre. Every roll here is drawn before any
		// skip so a tile's random sequence never depends on what else is in the level.
		float Out, Chance;
		EvaluateFalloff(Unclipped.GetCenter(), Out, Chance);
		const bool bBuild = Picks.FRand() < Chance * Rules.Density;
		const float Cap = FMath::Lerp(MaxHeight, EdgeMaxHeight, Out);
		// Main streets stay open: the lot gives up whatever reaches into a corridor (all of it if it's inside one).
		const FBox2D Lot = ClipToMainStreets(Unclipped, Zoning);
		const bool bOnMainStreet = !Lot.bIsValid || Lot.GetSize().GetMin() < 1000.f;
		if (!Cell.bTerrace)
		{
			if (bBuild && Rules.bBuild && !bOnMainStreet && !IsExcluded(Lot))
			{
				BuildLayer(Lot, Rules, GroundZ, FMath::Min(Cap, Rules.MaxHeight), Out, true);
			}
			continue;
		}

		// Terrace: a deck over the lot and half the streets around it (neighbouring lots' decks meet over the street),
		// then either one two-level building through it, or the undercity below and the top district above.
		const FKCDistrictProfile& Top = RulesFor(Cell.Top);
		const bool bTwoLevel = Picks.FRand() < Zoning.TwoLevelShare;
		const bool bTopBuild = Picks.FRand() < Chance * Top.Density;
		const bool bRamp = Picks.FRand() < Zoning.RampShare;
		if (bOnMainStreet || IsExcluded(Lot))
		{
			continue;
		}
		const float DeckTop = GroundZ + Cell.DeckHeight;
		// The deck spans the side streets but stops at the main streets' corridors.
		const FBox2D DeckArea = ClipToMainStreets(Lot.ExpandBy(Layout.Pavement + Layout.StreetWidth * 0.5f), Zoning);
		if (bRamp)
		{
			// The deck rings the lot (the margins over the streets) and the lot itself is the stairwell.
			const float Z0 = DeckTop - DeckThickness;
			AddBox(Deck, FBox(FVector(DeckArea.Min, Z0), FVector(DeckArea.Max.X, Lot.Min.Y, DeckTop)), ByMesh, Loaded);
			AddBox(Deck, FBox(FVector(DeckArea.Min.X, Lot.Max.Y, Z0), FVector(DeckArea.Max, DeckTop)), ByMesh, Loaded);
			AddBox(Deck, FBox(FVector(DeckArea.Min.X, Lot.Min.Y, Z0), FVector(Lot.Min.X, Lot.Max.Y, DeckTop)), ByMesh, Loaded);
			AddBox(Deck, FBox(FVector(Lot.Max.X, Lot.Min.Y, Z0), FVector(DeckArea.Max.X, Lot.Max.Y, DeckTop)), ByMesh, Loaded);
			TArray<FKCShapePart> Ramp;
			ComposeRamp(Lot.GetSize(), Cell.DeckHeight, 30.f, Ramp);
			PlaceParts(Ramp, FVector(Lot.GetCenter(), GroundZ), Deck, ByMesh, Loaded);
			continue;
		}
		AddBox(Deck, FBox(FVector(DeckArea.Min, DeckTop - DeckThickness), FVector(DeckArea.Max, DeckTop)), ByMesh, Loaded);
		if (bTwoLevel && Top.bBuild)
		{
			// One building from the ground to well above the deck: a street level at its foot and another on the deck.
			FKCDistrictProfile Through = Top;
			Through.MinHeight = Cell.DeckHeight + 1000.f;
			Through.MinFill = 0.f;
			BuildLayer(Lot, Through, GroundZ, Cell.DeckHeight + FMath::Min(Cap, Top.MaxHeight), Out, false);
			continue;
		}
		const float Headroom = Cell.DeckHeight - DeckThickness - 100.f;
		const int32 Below = bBuild && Rules.bBuild ? BuildLayer(Lot, Rules, GroundZ, FMath::Min(Headroom, Rules.MaxHeight), Out, true) : 0;
		if (Below == 0)
		{
			// Nothing underneath holds this part of the deck up: a column does.
			const FVector2D C = Lot.GetCenter();
			const FVector2D W(ColumnWidth * 0.5f);
			AddBox(Deck, FBox(FVector(C - W, GroundZ), FVector(C + W, DeckTop - DeckThickness)), ByMesh, Loaded);
		}
		if (bTopBuild && Top.bBuild)
		{
			BuildLayer(Lot, Top, DeckTop, FMath::Min(Cap, Top.MaxHeight), Out, true);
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
