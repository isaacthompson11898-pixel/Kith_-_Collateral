#include "KC/KCCityStreamer.h"

#include "KC/KCCityTuning.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Algo/Count.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"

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
	if (Tuning)
	{
		Tuning->ApplyTo(this);
	}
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
	GlowLevelBuildings();
}

void AKCCityStreamer::GlowLevelBuildings()
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (*It == this)
		{
			continue;
		}
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				if (UMaterialInstanceDynamic* Glow = NightGlowFor(Mesh->GetMaterial(Slot)))
				{
					Mesh->SetMaterial(Slot, Glow);
				}
			}
		}
	}
}

UMaterialInstanceDynamic* AKCCityStreamer::NightGlowFor(UMaterialInterface* Material)
{
	if (!Material || !NightGlowMaterials.Contains(Material))
	{
		return nullptr;
	}
	TObjectPtr<UMaterialInstanceDynamic>& Glow = NightGlows.FindOrAdd(Material);
	if (!Glow)
	{
		Glow = UMaterialInstanceDynamic::Create(Material, this);
		Glow->SetScalarParameterValue(NightGlowParameter, NightGlowAmount * LastNight);
	}
	return Glow;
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
	UpdateTrains(View, GetWorld()->GetTimeSeconds());
	UpdateSkyTraffic(View, GetWorld()->GetTimeSeconds());
	if (CityParameters)
	{
		// Pack windows follow the day-night actor's "Night" (only touched when it actually changes).
		const float Night = UKismetMaterialLibrary::GetScalarParameterValue(this, CityParameters, TEXT("Night"));
		if (!FMath::IsNearlyEqual(Night, LastNight, 0.005f))
		{
			ApplyNightGlow(Night);
		}
	}
	// Lamps change only as the player walks; a few times a second is plenty.
	LampLightTimer -= DeltaTime;
	if (LampLightTimer <= 0.f)
	{
		LampLightTimer = 0.25f;
		UpdateLampLights(View);
	}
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
		const FTile* Existing = Tiles.Find(Tile);
		const FBox2D Bounds(FVector2D(Tile) * TileSize, (FVector2D(Tile) + 1.f) * TileSize);
		const float DetailReach = FMath::Max(0.f, DetailRadius) * (Existing && Existing->bDetailed ? 1.3f : 1.f);
		const bool bDetailed = bEnableDetails && Bounds.ComputeSquaredDistanceToPoint(Here) <= FMath::Square(DetailReach);
		if (!Existing || Existing->bDetailed != bDetailed)
		{
			if (Existing)
			{
				UnloadTile(Tile);
			}
			LoadTile(Tile, bDetailed);
			SetTileCollision(Tiles[Tile], NearEnoughToTouch(Tile));
			--Budget;
		}
	}
}

int32 AKCCityStreamer::RailKind(int32 K, int32 MetroEvery, int32 CommuterEvery)
{
	if (CommuterEvery > 0 && K % CommuterEvery == 0)
	{
		return 2;
	}
	return MetroEvery > 0 && K % MetroEvery == 0 ? 1 : 0;
}

bool AKCCityStreamer::IsUnderground(const FVector2D& P, float Reach) const
{
	return FVector2D::Distance(P, CityCenter) < CoreRadius || IsExcluded(FBox2D(P - FVector2D(Reach), P + FVector2D(Reach)));
}

float AKCCityStreamer::RailTop(int32 Axis, int32 K) const
{
	const int32 Kind = RailKind(FMath::Abs(K), MetroEvery, CommuterEvery);
	return Kind == 0 ? 0.f : GroundZ + (Kind == 2 ? CommuterHeight : MetroHeight) + (Axis == 1 ? CrossingRise : 0.f);
}

double AKCCityStreamer::TrainTravel(double Time, float StopSpacing, float Speed, float Dwell)
{
	const double Run = StopSpacing / FMath::Max(Speed, 1.f);
	const double Cycle = Run + Dwell;
	const double Hops = FMath::FloorToDouble(Time / Cycle);
	const double Into = FMath::Clamp((Time - Hops * Cycle - Dwell) / Run, 0.0, 1.0);
	// Cosine ease: pulls away from one stop and slows into the next.
	return (Hops + (1.0 - FMath::Cos(Into * UE_DOUBLE_PI)) * 0.5) * StopSpacing;
}

void AKCCityStreamer::UpdateTrains(const FVector& View, double Time)
{
	const float S = Zoning.MainStreetSpacing;
	if (!TrainPiece || S <= 0.f)
	{
		return;
	}
	if (!Trains)
	{
		Trains = NewObject<UInstancedStaticMeshComponent>(this, TEXT("Trains"));
		Trains->SetupAttachment(GetRootComponent());
		Trains->SetMobility(EComponentMobility::Movable);
		Trains->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Trains->SetStaticMesh(TrainPiece);
		Trains->RegisterComponent();
	}
	const FBox Bounds = TrainPiece->GetBoundingBox();
	const float CarLength = Bounds.GetSize().X, Gap = 100.f;
	TArray<FTransform> Cars;
	const FVector2D V(View);
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		const int32 Other = 1 - Axis;
		const float Lo = V[Axis] - LoadRadius, Hi = V[Axis] + LoadRadius;
		for (int32 K = FMath::FloorToInt((V[Other] - LoadRadius) / S); K <= FMath::CeilToInt((V[Other] + LoadRadius) / S); ++K)
		{
			const float Top = RailTop(Axis, K);
			if (Top <= 0.f)
			{
				continue;
			}
			// Metro stops at every crossing; commuter trains only where a metro line crosses.
			const bool bCommuter = RailKind(FMath::Abs(K), MetroEvery, CommuterEvery) == 2;
			const float Stop = bCommuter && MetroEvery > 0 ? S * MetroEvery : S;
			const int32 NumCars = bCommuter ? CommuterCars : MetroCars;
			const double Headway = double(Stop) * TrainHeadway;
			const double Travel = TrainTravel(Time, Stop, TrainSpeed, TrainDwell);
			for (const int32 Dir : { 1, -1 })
			{
				// Each way on its own track; the timetable runs the same both ways, mirrored.
				const double Phase = FMath::Fmod(Dir * Travel, Headway);
				const float Across = K * S + Dir * ViaductWidth * 0.25f;
				const FQuat Rot = FRotator(0.f, (Axis == 0 ? 0.f : 90.f) + (Dir > 0 ? 0.f : 180.f), 0.f).Quaternion();
				for (int64 N = FMath::FloorToInt64((Lo - Phase) / Headway); N * Headway + Phase <= Hi; ++N)
				{
					const double Mid = N * Headway + Phase;
					for (int32 C = 0; C < NumCars; ++C)
					{
						FVector2D P;
						P[Axis] = Mid + (C - (NumCars - 1) * 0.5f) * (CarLength + Gap);
						P[Other] = Across;
						if (!IsUnderground(P, CarLength * 0.5f))
						{
							// Wheels on the track bed (40 cm over the deck).
							const FVector At(P, Top + 40.f);
							Cars.Emplace(Rot, At - Rot.RotateVector(FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z)));
						}
					}
				}
			}
		}
	}
	if (Cars.Num() == Trains->GetInstanceCount())
	{
		Trains->BatchUpdateInstancesTransforms(0, Cars, /*bWorldSpace=*/true, /*bMarkRenderStateDirty=*/true);
	}
	else
	{
		Trains->ClearInstances();
		Trains->AddInstances(Cars, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/true);
	}
}

void AKCCityStreamer::BuildSkySigns(const FIntPoint& Tile, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	const float S = Zoning.MainStreetSpacing;
	if (SkySigns.IsEmpty() || SkySignHeights.IsEmpty() || S <= 0.f || SkySignSpacing <= 0.f)
	{
		return;
	}
	const FVector2D Min = FVector2D(Tile) * TileSize;
	const int32 Count = FMath::Max(1, FMath::RoundToInt(TileSize / SkySignSpacing));
	// Main streets are open to the sky, so boards hung in them never meet a building; they keep to the edges, clear of the rail.
	const float EdgeOffset = FMath::Max(0.f, Zoning.MainStreetWidth * 0.5f - 600.f);
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		const int32 Other = 1 - Axis;
		for (int32 K = FMath::CeilToInt(Min[Other] / S); K * S < Min[Other] + TileSize; ++K)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				FVector2D At;
				At[Axis] = Min[Axis] + (I + 0.5f) * TileSize / Count;
				At[Other] = K * S;
				if (IsExcluded(FBox2D(At - FVector2D(1000.f), At + FVector2D(1000.f))))
				{
					continue;	// not over the hand-built city
				}
				for (int32 J = 0; J < SkySignHeights.Num(); ++J)
				{
					FRandomStream Pick(HashCombine(HashCombine(GetTypeHash(K), GetTypeHash(I + J * 131)), WorldSeed + Axis * 7919 + Tile.X * 31 + Tile.Y));
					const FKCCityAttachment& Spec = SkySigns[Pick.RandRange(0, SkySigns.Num() - 1)];
					if (!Spec.Mesh)
					{
						continue;
					}
					FVector2D Here = At;
					Here[Other] += ((I + J + K) % 2 ? 1.f : -1.f) * EdgeOffset;
					// Two-sided: one board faces traffic each way along the street.
					for (const float Dir : { 1.f, -1.f })
					{
						FVector Normal = FVector::ZeroVector;
						Normal[Axis] = Dir;
						const FQuat Rot = Normal.Rotation().Quaternion() * FQuat(FVector::UpVector, FMath::DegreesToRadians(Spec.Yaw));
						const FVector Center(Here, GroundZ + SkySignHeights[J]);
						UHierarchicalInstancedStaticMeshComponent*& Part = ByMesh.FindOrAdd(Spec.Mesh);
						if (!Part)
						{
							Part = TakeComponent(Spec.Mesh);
							Into.Parts.Add(Part);
						}
						// Native size (hologram planes have no thickness to scale); backs 10 cm apart.
						Part->AddInstance(FTransform(Rot, Center + Normal * 5.f - Rot.RotateVector(Spec.Mesh->GetBoundingBox().GetCenter())), /*bWorldSpace=*/true);
					}
				}
			}
		}
	}
}

void AKCCityStreamer::BuildLaneGates(const FIntPoint& Tile, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	const float S = Zoning.MainStreetSpacing;
	if (!LaneGatePiece || SkySignHeights.IsEmpty() || S <= 0.f || LaneGateSpacing <= 0.f)
	{
		return;
	}
	const FVector2D Min = FVector2D(Tile) * TileSize;
	const int32 Count = FMath::Max(1, FMath::RoundToInt(TileSize / LaneGateSpacing));
	const FBox Bounds = LaneGatePiece->GetBoundingBox();
	TArray<FKCShapePart> Gates;
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		const int32 Other = 1 - Axis;
		for (int32 K = FMath::CeilToInt(Min[Other] / S); K * S < Min[Other] + TileSize; ++K)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				FVector2D At;
				At[Axis] = Min[Axis] + (I + 0.5f) * TileSize / Count;
				At[Other] = K * S;
				if (IsExcluded(FBox2D(At - FVector2D(2000.f), At + FVector2D(2000.f))))
				{
					continue;	// not over the hand-built city
				}
				// One gate on each lane (one per direction), its opening centred on the lane height, across the street.
				for (const float Side : { -1.f, 1.f })
				{
					for (const float Height : SkySignHeights)
					{
						FKCShapePart& Gate = Gates.AddDefaulted_GetRef();
						Gate.Center = FVector(At, GroundZ + Height - 700.f + Bounds.GetSize().Z * 0.5f);
						Gate.Center[Other] += Side * SkywayLaneOffset;
						Gate.Size = Bounds.GetSize();
						Gate.Yaw = Axis == 0 ? 90.f : 0.f;	// the frame's width runs across the street
					}
				}
			}
		}
	}
	PlaceParts(Gates, FVector::ZeroVector, LaneGatePiece, ByMesh, Into);
}

void AKCCityStreamer::SkyLaneCars(const FVector2D& View, float Radius, float Spacing, TConstArrayView<float> Heights, float LaneOffset,
	float CarSpacing, float Speed, double Time, int32 MeshCount, TArray<FSkyCar>& Out)
{
	if (Spacing <= 0.f || CarSpacing <= 0.f || MeshCount <= 0)
	{
		return;
	}
	auto Hash01 = [](uint32 H) { return (H % 100003u) / 100003.f; };
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		const int32 Other = 1 - Axis;
		const double Lo = View[Axis] - Radius, Hi = View[Axis] + Radius;
		for (int32 K = FMath::CeilToInt((View[Other] - Radius) / Spacing); K * Spacing <= View[Other] + Radius; ++K)
		{
			for (int32 H = 0; H < Heights.Num(); ++H)
			{
				for (const int32 Dir : { 1, -1 })
				{
					// Right-hand traffic: right of +X is +Y, right of +Y is -X.
					const float Side = Axis == 0 ? Dir : -Dir;
					const uint32 Stream = HashCombine(HashCombine(GetTypeHash(K), GetTypeHash(H * 4 + Axis * 2 + (Dir > 0))), 0x5ca1ab1eu);
					const double Start = Dir * Speed * Time + Hash01(Stream) * CarSpacing;
					const float Yaw = Axis == 0 ? (Dir > 0 ? 0.f : 180.f) : (Dir > 0 ? 90.f : -90.f);
					for (int64 N = FMath::CeilToInt64((Lo - Start) / CarSpacing); Start + N * CarSpacing <= Hi; ++N)
					{
						const uint32 Car = HashCombine(Stream, GetTypeHash(N));
						if (Hash01(Car) < 0.15f)
						{
							continue;	// the odd gap
						}
						FVector P;
						P[Axis] = Start + N * CarSpacing;
						P[Other] = K * Spacing + Side * LaneOffset + (Hash01(Car * 7u) - 0.5f) * 400.f;
						P.Z = Heights[H] + (Hash01(Car * 13u) - 0.5f) * 600.f;
						Out.Add({ P, Yaw, int32(Car % uint32(MeshCount)) });
					}
				}
			}
		}
	}
}

bool AKCCityStreamer::PadCarPose(double Time, float Phase, float Cycle, const FVector& Pad, const FVector& LaneIn, const FVector& LaneOut, FVector& OutLocation, float& OutYaw)
{
	constexpr float Cross = 8.f, Drop = 12.f, Park = 30.f;
	const float T = float(FMath::Fmod(Time + Phase, double(FMath::Max(Cycle, 2.f * (Cross + Drop) + Park))));
	auto Ease = [](float A) { return 0.5f - 0.5f * FMath::Cos(FMath::Clamp(A, 0.f, 1.f) * UE_PI); };
	const FVector AboveIn(Pad.X, Pad.Y, LaneIn.Z), AboveOut(Pad.X, Pad.Y, LaneOut.Z);
	const float LandingYaw = FVector2D(AboveIn - LaneIn).GetSafeNormal().IsNearlyZero() ? 0.f : FMath::RadiansToDegrees(FMath::Atan2(AboveIn.Y - LaneIn.Y, AboveIn.X - LaneIn.X));
	const float LeavingYaw = FMath::RadiansToDegrees(FMath::Atan2(LaneOut.Y - AboveOut.Y, LaneOut.X - AboveOut.X));
	if (T < Cross)
	{
		OutLocation = FMath::Lerp(LaneIn, AboveIn, Ease(T / Cross));	// out of the lane, over to the pad
		OutYaw = LandingYaw;
	}
	else if (T < Cross + Drop)
	{
		OutLocation = FMath::Lerp(AboveIn, Pad, Ease((T - Cross) / Drop));	// down onto it
		OutYaw = LandingYaw;
	}
	else if (T < Cross + Drop + Park)
	{
		OutLocation = Pad;
		OutYaw = LandingYaw;
	}
	else if (T < Cross + 2.f * Drop + Park)
	{
		OutLocation = FMath::Lerp(Pad, AboveOut, Ease((T - Cross - Drop - Park) / Drop));	// straight up
		OutYaw = FMath::Lerp(LandingYaw, LandingYaw + FMath::FindDeltaAngleDegrees(LandingYaw, LeavingYaw), Ease((T - Cross - Drop - Park) / Drop));	// turning to leave
	}
	else if (T < 2.f * (Cross + Drop) + Park)
	{
		OutLocation = FMath::Lerp(AboveOut, LaneOut, Ease((T - Cross - 2.f * Drop - Park) / Cross));	// back out into the lane
		OutYaw = LeavingYaw;
	}
	else
	{
		return false;
	}
	return true;
}

void AKCCityStreamer::UpdateSkyTraffic(const FVector& View, double Time)
{
	if (SkyCars.IsEmpty())
	{
		return;
	}
	TArray<FSkyCar> Cars;
	SkyLaneCars(FVector2D(View), SkyTrafficRadius, Zoning.MainStreetSpacing, SkySignHeights, SkywayLaneOffset, SkyCarSpacing, SkyCarSpeed, Time, SkyCars.Num(), Cars);
	for (FSkyCar& Car : Cars)
	{
		Car.Location.Z += GroundZ;
	}
	// Not over the hand-built city, whose lanes aren't laid out for this.
	Cars.RemoveAll([this](const FSkyCar& Car) { return IsExcluded(FBox2D(FVector2D(Car.Location) - FVector2D(500.f), FVector2D(Car.Location) + FVector2D(500.f))); });
	// Pads near the player: a car coming in, parked or leaving, each pad on its own cycle.
	for (const UHierarchicalInstancedStaticMeshComponent* Part : InUse)
	{
		if (!LandingPadPiece || !Part || Part->GetStaticMesh() != LandingPadPiece)
		{
			continue;
		}
		for (int32 i = 0; i < Part->GetInstanceCount(); ++i)
		{
			FTransform Xf;
			Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
			const FVector Pad = Xf.GetLocation();
			if (FVector::DistSquared2D(Pad, View) > FMath::Square(PadTrafficRadius))
			{
				continue;
			}
			const uint32 Seed = GetTypeHash(FIntVector(FMath::RoundToInt(Pad.X), FMath::RoundToInt(Pad.Y), FMath::RoundToInt(Pad.Z)));
			// The lane it uses: the nearest main street, the lane on the pad's side, at the lowest lane height 30 m
			// clear of the pad (the highest if none is).
			const float S = Zoning.MainStreetSpacing;
			if (S <= 0.f || SkySignHeights.IsEmpty())
			{
				continue;
			}
			const double OffX = Pad.X - FMath::RoundToDouble(Pad.X / S) * S, OffY = Pad.Y - FMath::RoundToDouble(Pad.Y / S) * S;
			const int32 Across = FMath::Abs(OffX) < FMath::Abs(OffY) ? 0 : 1;	// the street lies across this axis
			const int32 Along = 1 - Across;
			const float Side = (Across == 0 ? OffX : OffY) >= 0.0 ? 1.f : -1.f;
			// Right-hand: a lane on the + side of a street along X runs +X; along Y, the + side runs -Y.
			const float Dir = Along == 0 ? Side : -Side;
			float LaneZ = SkySignHeights.Last();
			for (const float H : SkySignHeights)
			{
				if (GroundZ + H >= Pad.Z + 3000.f)
				{
					LaneZ = H;
					break;
				}
			}
			FVector LaneIn, LaneOut;
			LaneIn[Across] = LaneOut[Across] = FMath::RoundToDouble(Pad[Across] / S) * S + Side * SkywayLaneOffset;
			LaneIn[Along] = Pad[Along] - Dir * PadLaneReach;
			LaneOut[Along] = Pad[Along] + Dir * PadLaneReach;
			LaneIn.Z = LaneOut.Z = FMath::Max(GroundZ + LaneZ, Pad.Z + 3000.f);
			FVector At;
			float Yaw;
			if (PadCarPose(Time, (Seed % 1000u) / 1000.f * PadCycle, PadCycle, Pad + FVector(0.f, 0.f, 60.f), LaneIn, LaneOut, At, Yaw))
			{
				Cars.Add({ At, Yaw, int32(Seed % uint32(SkyCars.Num())) });	// on the deck, 60 cm up
			}
		}
	}
	// Into one instanced component per car mesh.
	while (SkyCarParts.Num() < SkyCars.Num())
	{
		UInstancedStaticMeshComponent* Part = NewObject<UInstancedStaticMeshComponent>(this);
		Part->SetupAttachment(GetRootComponent());
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetStaticMesh(SkyCars[SkyCarParts.Num()].Mesh);
		Part->RegisterComponent();
		SkyCarParts.Add(Part);
	}
	TArray<TArray<FTransform>> PerMesh;
	PerMesh.SetNum(SkyCars.Num());
	for (const FSkyCar& Car : Cars)
	{
		const FKCCityAttachment& Spec = SkyCars[Car.Mesh];
		if (!Spec.Mesh)
		{
			continue;
		}
		// Heading Yaw with the mesh's own nose direction taken off; the mesh's base centre sits on Location.
		const FQuat Rot(FVector::UpVector, FMath::DegreesToRadians(Car.Yaw - Spec.Yaw));
		const FBox Bounds = Spec.Mesh->GetBoundingBox();
		PerMesh[Car.Mesh].Emplace(Rot, Car.Location - Rot.RotateVector(FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z)));
	}
	for (int32 i = 0; i < SkyCarParts.Num(); ++i)
	{
		UInstancedStaticMeshComponent* Part = SkyCarParts[i];
		if (PerMesh.IsValidIndex(i) && PerMesh[i].Num() == Part->GetInstanceCount())
		{
			Part->BatchUpdateInstancesTransforms(0, PerMesh[i], /*bWorldSpace=*/true, /*bMarkRenderStateDirty=*/true);
		}
		else
		{
			Part->ClearInstances();
			if (PerMesh.IsValidIndex(i))
			{
				Part->AddInstances(PerMesh[i], /*bShouldReturnIndices=*/false, /*bWorldSpace=*/true);
			}
		}
	}
}

int32 AKCCityStreamer::GetSkyCarCount() const
{
	int32 Count = 0;
	for (const UInstancedStaticMeshComponent* Part : SkyCarParts)
	{
		Count += Part ? Part->GetInstanceCount() : 0;
	}
	return Count;
}

void AKCCityStreamer::UpdateLampLights(const FVector& View)
{
	TSet<const UStaticMesh*> LampMeshes;
	for (const TPair<EKCDistrict, FKCDistrictProfile>& Pair : Districts)
	{
		if (Pair.Value.StreetLamp)
		{
			LampMeshes.Add(Pair.Value.StreetLamp);
		}
	}
	// Bulb positions of the lamps within reach, nearest first.
	TArray<FVector> Bulbs;
	for (const UHierarchicalInstancedStaticMeshComponent* Part : InUse)
	{
		if (!Part || !LampMeshes.Contains(Part->GetStaticMesh()))
		{
			continue;
		}
		// A plain scan: the instance tree of a freshly built tile isn't ready for sphere queries yet.
		for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
		{
			FTransform Xf;
			Part->GetInstanceTransform(Index, Xf, /*bWorldSpace=*/true);
			const FVector Bulb = Xf.TransformPosition(LampLightOffset);
			if (FVector::DistSquared(Bulb, View) <= FMath::Square(LampLightRadius))
			{
				Bulbs.Add(Bulb);
			}
		}
	}
	Bulbs.Sort([&View](const FVector& A, const FVector& B) { return FVector::DistSquared(A, View) < FVector::DistSquared(B, View); });
	// Lamps come on with the night (LastNight follows the day-night actor; 1 when there is none) and are off by day.
	const int32 Lit = LastNight > 0.02f ? FMath::Min(Bulbs.Num(), MaxLampLights) : 0;
	while (LampLights.Num() < Lit)
	{
		USpotLightComponent* Light = NewObject<USpotLightComponent>(this);
		Light->SetupAttachment(GetRootComponent());
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetCastShadows(false);
		// Diffuse: a wide cone fading from the middle, from a large soft source, with a gentle glow in the fog.
		Light->SetAttenuationRadius(3000.f);
		Light->SetOuterConeAngle(80.f);
		Light->SetInnerConeAngle(0.f);
		Light->SetSourceRadius(40.f);
		Light->SetSoftSourceRadius(80.f);
		Light->SetVolumetricScatteringIntensity(1.f);
		Light->RegisterComponent();
		LampLights.Add(Light);
	}
	for (int32 i = 0; i < LampLights.Num(); ++i)
	{
		USpotLightComponent* Light = LampLights[i];
		const bool bOn = i < Lit;
		Light->SetVisibility(bOn);
		if (bOn)
		{
			Light->SetWorldLocationAndRotation(Bulbs[i], FRotator(-90.f, 0.f, 0.f));	// shining straight down
			Light->SetIntensity(LampLightIntensity * LastNight);
			Light->SetLightColor(LampLightColor);
		}
	}
}

int32 AKCCityStreamer::GetLitLampCount() const
{
	return Algo::CountIf(LampLights, [](const USpotLightComponent* L) { return L && L->IsVisible(); });
}

void AKCCityStreamer::BuildTransit(const FIntPoint& Tile, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	UStaticMesh* Mesh = TransitPiece ? TransitPiece.Get() : DeckPiece ? DeckPiece.Get() : BoxPieces.Num() > 0 ? BoxPieces[0].Get() : nullptr;
	const float S = Zoning.MainStreetSpacing;
	if (!Mesh || S <= 0.f)
	{
		return;
	}
	const FVector2D Min = FVector2D(Tile) * TileSize, Max = Min + FVector2D(TileSize);
	auto Underground = [this](const FVector2D& P, float Reach) { return IsUnderground(P, Reach); };
	auto LineTop = [this](int32 Axis, int32 K) { return RailTop(Axis, K); };
	// A box spanning From..To along Axis at Across on the other axis, Width wide, Z0..Z1.
	auto Strip = [&](int32 Axis, float Across, float From, float To, float Width, float Z0, float Z1)
	{
		FVector BMin, BMax;
		BMin[Axis] = From;
		BMax[Axis] = To;
		BMin[1 - Axis] = Across - Width * 0.5f;
		BMax[1 - Axis] = Across + Width * 0.5f;
		BMin.Z = Z0;
		BMax.Z = Z1;
		AddBox(Mesh, FBox(BMin, BMax), ByMesh, Into);
	};
	const int32 K0[2] = { FMath::CeilToInt(Min.X / S), FMath::CeilToInt(Min.Y / S) };
	const int32 K1[2] = { FMath::CeilToInt(Max.X / S) - 1, FMath::CeilToInt(Max.Y / S) - 1 };

	// Viaducts: a line along Axis lies on the main street at Across = K * S; this tile lays the part inside it.
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		const int32 Other = 1 - Axis;
		for (int32 K = K0[Other]; K <= K1[Other]; ++K)
		{
			const float Top = LineTop(Axis, K);
			if (Top <= 0.f)
			{
				continue;
			}
			const float Across = K * S, Bottom = Top - ViaductDepth;
			// Spans between piers; runs of spans above ground become one deck with its track beds and parapets.
			const int32 Spans = FMath::Max(1, FMath::RoundToInt(TileSize / ViaductPierSpacing));
			const float Span = TileSize / Spans;
			float RunFrom = 0.f;
			bool bInRun = false;
			auto Flush = [&](float RunTo)
			{
				Strip(Axis, Across, RunFrom, RunTo, ViaductWidth, Bottom, Top);
				for (const float Track : { -0.25f, 0.25f })
				{
					Strip(Axis, Across + Track * ViaductWidth, RunFrom, RunTo, 150.f, Top, Top + 40.f);
				}
				for (const float Side : { -0.5f, 0.5f })
				{
					Strip(Axis, Across + Side * (ViaductWidth - 30.f), RunFrom, RunTo, 30.f, Top, Top + 110.f);
				}
				bInRun = false;
			};
			for (int32 Sp = 0; Sp < Spans; ++Sp)
			{
				const float From = Min[Axis] + Sp * Span;
				FVector2D Mid;
				Mid[Axis] = From + Span * 0.5f;
				Mid[Other] = Across;
				if (Underground(Mid, Span * 0.5f))
				{
					if (bInRun)
					{
						Flush(From);
					}
					continue;
				}
				if (!bInRun)
				{
					RunFrom = From;
					bInRun = true;
				}
				// A pier mid-span, in the street's median.
				const FVector2D W(ViaductPierWidth * 0.5f);
				AddBox(Mesh, FBox(FVector(Mid - W, GroundZ), FVector(Mid + W, Bottom)), ByMesh, Into);
			}
			if (bInRun)
			{
				Flush(Min[Axis] + TileSize);
			}
		}
	}

	// Stations at the main-street crossings in this tile where a line stops.
	for (int32 KX = K0[0]; KX <= K1[0]; ++KX)
	{
		for (int32 KY = K0[1]; KY <= K1[1]; ++KY)
		{
			const FVector2D C(KX * S, KY * S);
			// Line along X lies on street KY, line along Y on street KX. Metro stops at every crossing; commuter only at interchanges.
			const float TopX = LineTop(0, KY), TopY = LineTop(1, KX);
			const bool bMetroX = TopX > 0.f && RailKind(FMath::Abs(KY), MetroEvery, CommuterEvery) == 1;
			const bool bMetroY = TopY > 0.f && RailKind(FMath::Abs(KX), MetroEvery, CommuterEvery) == 1;
			const bool bStopX = TopX > 0.f && (bMetroX || TopY > 0.f);
			const bool bStopY = TopY > 0.f && (bMetroY || TopX > 0.f);
			if (!bStopX && !bStopY)
			{
				continue;
			}
			const float Off = ViaductWidth * 0.5f + PlatformWidth;	// platforms' outer edge from the line
			const bool bUnder = Underground(C, Off + 1000.f);
			float Highest = GroundZ + 400.f;	// underground: just an entrance kiosk
			for (int32 Axis = 0; Axis < 2 && !bUnder; ++Axis)
			{
				const bool bStop = Axis == 0 ? bStopX : bStopY;
				const float Top = Axis == 0 ? TopX : TopY;
				if (!bStop)
				{
					continue;
				}
				const float Across = C[1 - Axis];
				for (const float Side : { -1.f, 1.f })
				{
					const float Mid = Across + Side * (ViaductWidth + PlatformWidth) * 0.5f;
					Strip(Axis, Mid, C[Axis] - PlatformLength * 0.5f, C[Axis] + PlatformLength * 0.5f, PlatformWidth, Top - ViaductDepth, Top);
					// Canopy over the platform, 4 m up.
					Strip(Axis, Mid, C[Axis] - PlatformLength * 0.5f, C[Axis] + PlatformLength * 0.5f, PlatformWidth, Top + 400.f, Top + 450.f);
				}
				Highest = FMath::Max(Highest, Top + 450.f);
			}
			// Stair-and-lift tower in the corner beside both lines' platforms, from the street to the top platform.
			const FVector2D T0 = C + FVector2D(Off), T1 = T0 + FVector2D(800.f);
			AddBox(Mesh, FBox(FVector(T0, GroundZ), FVector(T1, Highest)), ByMesh, Into);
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
	const float RollUpper = Rolls.FRand();
	const float RollUpperTop = Rolls.FRand();
	const float RollUpperDeck = Rolls.FRand();
	float Out, Chance;
	EvaluateFalloff(BestCenter, Out, Chance);
	return ChooseCell(Out, FVector2D::Distance(BestCenter, CityCenter), RollUse, RollMix, RollTerrace, RollTop, RollDeck,
		RollUpper, RollUpperTop, RollUpperDeck, Zoning);
}

FKCDistrictCell AKCCityStreamer::ChooseCell(float Outskirts, float DistanceFromCenter, float RollUse, float RollMix, float RollTerrace,
	float RollTop, float RollDeck, float RollUpper, float RollUpperTop, float RollUpperDeck, const FKCZoning& Zone)
{
	// What goes on top of a deck, from one roll.
	auto ChooseTop = [&Zone](float Roll)
	{
		float Edge = Zone.TopTowerShare;
		if (Roll < Edge)
		{
			return EKCDistrict::Core;
		}
		if (Roll < (Edge += Zone.TopParkShare))
		{
			return EKCDistrict::Park;
		}
		if (Roll < (Edge += Zone.TopArenaShare))
		{
			return EKCDistrict::Arena;
		}
		if (Roll < (Edge += Zone.TopMarketShare))
		{
			return EKCDistrict::Market;
		}
		if (Roll < (Edge += Zone.TopIndustrialShare))
		{
			return EKCDistrict::Industrial;
		}
		return EKCDistrict::Residential;
	};

	FKCDistrictCell Cell;
	Cell.Ground = ChooseDistrict(Outskirts, RollUse, RollMix, Zone);
	// Terraces rise over housing, slums and markets (never the core, parks, arenas or industry), most of them next to
	// the core, thinning out to none at TerraceFadeEnd.
	const bool bEligible = Outskirts >= Zone.CoreUntil
		&& (Cell.Ground == EKCDistrict::Residential || Cell.Ground == EKCDistrict::Slum || Cell.Ground == EKCDistrict::Market);
	const float Share = Zone.TerraceShare * (1.f - FMath::SmoothStep(Zone.TerraceFadeStart, FMath::Max(Zone.TerraceFadeEnd, Zone.TerraceFadeStart + 1.f), DistanceFromCenter));
	if (bEligible && RollTerrace < Share)
	{
		Cell.bTerrace = true;
		Cell.Ground = EKCDistrict::Undercity;
		Cell.DeckHeight = FMath::Lerp(Zone.TerraceMinHeight, Zone.TerraceMaxHeight, RollDeck);
		Cell.Top = ChooseTop(RollTop);
	}

	// Upper layer: patchy, over whatever is below (ground district or lower terrace top) unless that's open space or industry.
	const EKCDistrict Under = Cell.bTerrace ? Cell.Top : Cell.Ground;
	const bool bUpperEligible = Outskirts >= Zone.CoreUntil && Under != EKCDistrict::Park && Under != EKCDistrict::Arena
		&& Under != EKCDistrict::Industrial && Under != EKCDistrict::DataCenter;
	const float UpperShare = Zone.UpperShare * (1.f - FMath::SmoothStep(Zone.UpperFadeStart, FMath::Max(Zone.UpperFadeEnd, Zone.UpperFadeStart + 1.f), DistanceFromCenter));
	if (bUpperEligible && RollUpper < UpperShare)
	{
		Cell.bUpper = true;
		Cell.UpperDeckHeight = FMath::Lerp(Zone.UpperMinHeight, Zone.UpperMaxHeight, RollUpperDeck);
		Cell.UpperTop = ChooseTop(RollUpperTop);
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
	// A rooftop landing pad on some buildings whose top is a box wide enough (own roll: never reshuffles the city).
	bool bPad = false;
	if (LandingPadPiece && PadShare > 0.f)
	{
		const FKCShapePart* Top = nullptr;
		for (const FKCShapePart& Part : Parts)
		{
			if (!Top || Part.Center.Z + Part.Size.Z * 0.5f > Top->Center.Z + Top->Size.Z * 0.5f)
			{
				Top = &Part;
			}
		}
		const FVector2D PadSize(LandingPadPiece->GetBoundingBox().GetSize());
		FRandomStream PadRoll(HashCombine(GetTypeHash(Plot.GetCenter()), WorldSeed + 4243));
		// Open sky over it: 30 m clear under any deck or height cap, so traffic can reach it.
		const bool bOpenSky = Top && Top->Center.Z + Top->Size.Z * 0.5f + 3000.f <= Limit;
		if (Top && bOpenSky && Top->Primitive == FKCShapePart::Box && FMath::IsNearlyZero(Top->Pitch) && FVector2D(Top->Size).GetMin() >= PadSize.GetMax() + 200.f
			&& PadRoll.FRand() < PadShare)
		{
			const FBox PadBounds = LandingPadPiece->GetBoundingBox();
			const FVector Roof = Ground + Top->Center + FVector(0.f, 0.f, Top->Size.Z * 0.5f);
			FKCShapePart Pad;
			Pad.Center = Roof + FVector(0.f, 0.f, PadBounds.GetSize().Z * 0.5f);
			Pad.Size = PadBounds.GetSize();
			PlaceParts(MakeArrayView(&Pad, 1), FVector::ZeroVector, LandingPadPiece, ByMesh, Into);
			bPad = true;
		}
	}
	if (Into.bDetailed)
	{
		FKCDistrictProfile NoRoofClutter;
		if (bPad)
		{
			NoRoofClutter = Rules;
			NoRoofClutter.RoofDetails.Reset();	// the pad has the roof
		}
		DressShape(Parts, Ground, Limit, bPad ? NoRoofClutter : Rules, ByMesh, Into);
		// Upright boxes are walls a door or sign can stand against (round and prism walls would leave them floating).
		TArray<FBox, TInlineAllocator<8>> Solids;
		for (const FKCShapePart& Part : Parts)
		{
			if (Part.Primitive == FKCShapePart::Box && FMath::IsNearlyZero(Part.Pitch) && FMath::IsNearlyZero(FMath::Fmod(Part.Yaw, 180.f)))
			{
				Solids.Emplace(Ground + Part.Center - Part.Size * 0.5, Ground + Part.Center + Part.Size * 0.5);
			}
		}
		DressFaces(Solids, Rules, ByMesh, Into);
	}
	return true;
}

bool AKCCityStreamer::BuildPlot(const FBox2D& Plot, float BaseZ, TConstArrayView<TObjectPtr<UStaticMesh>> Meshes, const FKCDistrictProfile& Rules, float HeightCap, float MinHeightHere,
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
	const FTransform Placed = PlotRelative * FTransform(Ground);
	Part->AddInstance(Placed, /*bWorldSpace=*/true);
	if (Into.bDetailed)
	{
		const FBox Solid = Mesh->GetBoundingBox().TransformBy(Placed);
		DressFaces(MakeArrayView(&Solid, 1), Rules, ByMesh, Into);
	}
	return true;
}

void AKCCityStreamer::DressFaces(TConstArrayView<FBox> Solids, const FKCDistrictProfile& Rules,
	TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	constexpr int32 MaxSigns = 36;
	constexpr float SignStep = 550.f, BladeDepth = 260.f, FlatDepth = 180.f;
	if (Solids.IsEmpty())
	{
		return;
	}
	FBox All(ForceInit);
	for (const FBox& S : Solids)
	{
		All += S;
	}
	// Own picks, so dressing never reshuffles the buildings (they must match at both detail levels).
	FRandomStream Picks(HashCombine(GetTypeHash(FVector2D(All.GetCenter())), WorldSeed + 313));
	TArray<FBox, TInlineAllocator<24>> Taken;
	// Spec against the Side face of Solids[Own] (bit 0 -X, 1 +X, 2 -Y, 3 +Y), back on the wall, bottom at Bottom.
	auto Mount = [&](const FKCCityAttachment& Spec, int32 Own, int32 Side, float Bottom, float AlongOffset, float MaxDepth)
	{
		if (!Spec.Mesh)
		{
			return false;
		}
		const FBox& Wall = Solids[Own];
		const int32 Axis = Side / 2, Along = 1 - Axis;
		FVector Normal = FVector::ZeroVector;
		Normal[Axis] = Side % 2 ? 1.f : -1.f;
		const FQuat Facing = Normal.Rotation().Quaternion();
		const FQuat Orient(FVector::UpVector, FMath::DegreesToRadians(Spec.Yaw));
		const FBox Aligned = Spec.Mesh->GetBoundingBox().TransformBy(FTransform(Orient));
		const FVector Size = Aligned.GetSize();
		if (Size.ContainsNaN() || Size.Z <= 0.f || Size.X > MaxDepth || Size.Y + FMath::Abs(AlongOffset) * 2.f + 100.f > Wall.GetSize()[Along])
		{
			return false;
		}
		FVector Anchor = Wall.GetCenter() + Normal * 3.f;
		Anchor[Axis] = (Side % 2 ? Wall.Max[Axis] : Wall.Min[Axis]) + Normal[Axis] * 3.f;
		Anchor[Along] += AlongOffset;
		Anchor.Z = Bottom;
		const FVector Pivot(Aligned.Min.X, Aligned.GetCenter().Y, Aligned.Min.Z);
		const FTransform Transform(Facing * Orient, Anchor - Facing.RotateVector(Pivot));
		const FBox Occupied = Spec.Mesh->GetBoundingBox().TransformBy(Transform);
		for (int32 i = 0; i < Solids.Num(); ++i)
		{
			if (i != Own && Occupied.Intersect(Solids[i].ExpandBy(-1.f)))
			{
				return false;
			}
		}
		// Touching is fine (bays side by side, an awning on its bay); overlapping is not.
		if (Taken.ContainsByPredicate([&Occupied](const FBox& T) { return T.ExpandBy(-1.f).Intersect(Occupied); }))
		{
			return false;
		}
		AddDetail(Spec.Mesh, Transform, ByMesh, Into);
		Taken.Add(Occupied);
		return true;
	};
	// The wall furthest out on Side among the solids standing at Level with at least Above of height over it.
	auto Outermost = [&](int32 Side, float Level, float Above)
	{
		int32 Best = INDEX_NONE;
		for (int32 i = 0; i < Solids.Num(); ++i)
		{
			const FBox& S = Solids[i];
			if (S.Min.Z > Level + 1.f || S.Max.Z < Level + Above)
			{
				continue;
			}
			const int32 Axis = Side / 2;
			const bool bFurther = Best == INDEX_NONE || (Side % 2 ? S.Max[Axis] > Solids[Best].Max[Axis] : S.Min[Axis] < Solids[Best].Min[Axis]);
			Best = bFurther ? i : Best;
		}
		return Best;
	};
	int32 Signs = 0;
	for (int32 L = 0; L < LotLevels.Num(); ++L)
	{
		const float Level = LotLevels[L];
		// Signs stop short of the next deck up (and its slab).
		const float Ceiling = L + 1 < LotLevels.Num() ? LotLevels[L + 1] - UpperDeckThickness - 100.f : All.Max.Z - 30.f;
		if (Rules.Storefronts.IsEmpty())
		{
			// Every walkable level the building stands on or rises through gets a door on both long faces.
			for (const int32 Side : { 2, 3 })
			{
				const int32 Own = Outermost(Side, Level, 400.f);
				if (Own != INDEX_NONE)
				{
					Mount(Rules.Entrance, Own, Side, Level + 2.f, 0.f, FlatDepth);
				}
			}
		}
		else
		{
			// Shopfronts: a run of bays centred on every face at this level, a door bay in the middle, awnings over them.
			for (int32 Side = 0; Side < 4; ++Side)
			{
				const int32 Own = Outermost(Side, Level, 500.f);
				const FKCCityAttachment& First = Rules.Storefronts[0];
				if (Own == INDEX_NONE || !First.Mesh)
				{
					continue;
				}
				const FQuat Orient(FVector::UpVector, FMath::DegreesToRadians(First.Yaw));
				const float Bay = First.Mesh->GetBoundingBox().TransformBy(FTransform(Orient)).GetSize().Y + 4.f;	// a hair apart, so bays don't count as overlapping
				const int32 Bays = FMath::Min(6, FMath::FloorToInt((Solids[Own].GetSize()[1 - Side / 2] - 100.f) / Bay));
				for (int32 B = 0; B < Bays; ++B)
				{
					const float Offset = (B - (Bays - 1) * 0.5f) * Bay;
					const bool bDoor = B == Bays / 2 && !Rules.StorefrontDoors.IsEmpty();
					const TArray<FKCCityAttachment>& Choices = bDoor ? Rules.StorefrontDoors : Rules.Storefronts;
					const FKCCityAttachment& Shop = Choices[Picks.RandRange(0, Choices.Num() - 1)];
					if (Mount(Shop, Own, Side, Level + 2.f, Offset, FlatDepth) && !Rules.Awnings.IsEmpty())
					{
						const FKCCityAttachment& Awning = Rules.Awnings[Picks.RandRange(0, Rules.Awnings.Num() - 1)];
						Mount(Awning, Own, Side, Level + 2.f + Shop.Mesh->GetBoundingBox().GetSize().Z, Offset, FlatDepth);
					}
				}
			}
		}
		// Signs stacked up every face above the doors, alternating either side, as blades sticking out or flat on the wall.
		for (int32 Side = 0; Side < 4 && !Rules.Signs.IsEmpty(); ++Side)
		{
			const int32 Own = Outermost(Side, Level, 900.f);
			if (Own == INDEX_NONE)
			{
				continue;
			}
			const float FaceWidth = Solids[Own].GetSize()[1 - Side / 2];
			for (int32 K = 0; K < 6 && Signs < MaxSigns; ++K)
			{
				const FKCCityAttachment& Spec = Rules.Signs[Picks.RandRange(0, Rules.Signs.Num() - 1)];
				const float Bottom = Level + (Rules.Storefronts.IsEmpty() ? 450.f : 650.f) + K * SignStep;	// above the awnings
				const float Height = Spec.Mesh ? Spec.Mesh->GetBoundingBox().GetSize().Z : 0.f;
				if (Bottom + Height > FMath::Min(Ceiling, Solids[Own].Max.Z - 30.f))
				{
					break;
				}
				Signs += Mount(Spec, Own, Side, Bottom, FaceWidth * (K % 2 ? 0.3f : -0.3f), BladeDepth);
			}
		}
	}
}

void AKCCityStreamer::BuildServiceYard(const FBox2D& Yard, float BaseZ, float HeightCap, const FKCDistrictProfile& Rules, int32 Seed,
	TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	constexpr float AccessLane = 400.f, EdgeMargin = 100.f, EquipmentGap = 200.f;
	constexpr int32 MaxEquipment = 16;
	if (!Yard.bIsValid || Rules.ServiceYardMeshes.IsEmpty() || HeightCap <= 0.f)
	{
		return;
	}
	// Separate picks keep equipment changes from reshuffling the buildings in the rest of the tile.
	FRandomStream Picks(Seed);
	double Cursor = Yard.Min.X + EdgeMargin;
	for (int32 Slot = 0; Slot < MaxEquipment; ++Slot)
	{
		const int32 Start = Picks.RandRange(0, Rules.ServiceYardMeshes.Num() - 1);
		bool bFits = false;
		for (int32 Attempt = 0; Attempt < Rules.ServiceYardMeshes.Num(); ++Attempt)
		{
			UStaticMesh* Mesh = Rules.ServiceYardMeshes[(Start + Attempt) % Rules.ServiceYardMeshes.Num()];
			if (!Mesh)
			{
				continue;
			}
			const FBox Bounds = Mesh->GetBoundingBox();
			const FVector Size = Bounds.GetSize();
			if (!Bounds.IsValid || Size.ContainsNaN() || Size.GetMin() <= 1.f || Size.Z > HeightCap)
			{
				continue;
			}
			const bool bTurn = Size.Y > Size.X;
			const FVector2D Foot = bTurn ? FVector2D(Size.Y, Size.X) : FVector2D(Size.X, Size.Y);
			if (Cursor + Foot.X > Yard.Max.X - EdgeMargin || Foot.Y + AccessLane + EdgeMargin * 2.f > Yard.GetSize().Y)
			{
				continue;
			}
			const FVector Center(Cursor + Foot.X * 0.5, Yard.Max.Y - EdgeMargin - Foot.Y * 0.5, BaseZ);
			const float Free = AKCCityBlockout::FreeHeightAt(GetWorld(), Center, FQuat::Identity, Foot * 0.5, HeightCap, this);
			if (Size.Z > Free)
			{
				continue;
			}
			UHierarchicalInstancedStaticMeshComponent*& Part = ByMesh.FindOrAdd(Mesh);
			if (!Part)
			{
				Part = TakeComponent(Mesh);
				Into.Parts.Add(Part);
			}
			const FQuat Turn = bTurn ? FQuat(FVector::UpVector, UE_HALF_PI) : FQuat::Identity;
			const FVector Pivot(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
			Part->AddInstance(FTransform(Turn, Center - Turn.RotateVector(Pivot)), /*bWorldSpace=*/true);
			Cursor += Foot.X + EquipmentGap;
			bFits = true;
			break;
		}
		if (!bFits)
		{
			break;
		}
	}
}

void AKCCityStreamer::AddDetail(UStaticMesh* Mesh, const FTransform& Transform,
	TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	if (!Mesh) return;
	UHierarchicalInstancedStaticMeshComponent*& Part = ByMesh.FindOrAdd(Mesh);
	if (!Part)
	{
		Part = TakeComponent(Mesh);
		Into.Parts.Add(Part);
		Part->SetCullDistances(FMath::Max(10000.f, DetailRadius * 0.7f), FMath::Max(10000.f, DetailRadius));
	}
	Part->AddInstance(Transform, /*bWorldSpace=*/true);
}

void AKCCityStreamer::DressShape(TConstArrayView<FKCShapePart> Parts, const FVector& Ground, float HeightCap, const FKCDistrictProfile& Rules,
	TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	FRandomStream Picks(HashCombine(GetTypeHash(Ground), WorldSeed + 5471));
	int32 Mounted = 0, RoofCount = 0, Trimmed = 0;
	TArray<FBox, TInlineAllocator<16>> MountedBounds;
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		const FKCShapePart& Shape = Parts[Index];
		if (Shape.Primitive != FKCShapePart::Box || !FMath::IsNearlyZero(Shape.Pitch)) continue;
		const FBox Wall(Ground + Shape.Center - Shape.Size * 0.5, Ground + Shape.Center + Shape.Size * 0.5);
		auto ClearOfOtherParts = [&](const FBox& Candidate)
		{
			for (int32 Other = 0; Other < Parts.Num(); ++Other)
			{
				if (Other == Index) continue;
				const FKCShapePart& P = Parts[Other];
				if (Candidate.Intersect(FBox(Ground + P.Center - P.Size * 0.5, Ground + P.Center + P.Size * 0.5))) return false;
			}
			return true;
		};
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const int32 Axis = Side / 2, Along = 1 - Axis;
			const float Sign = Side % 2 ? 1.f : -1.f;
			FVector Normal = FVector::ZeroVector;
			Normal[Axis] = Sign;
			FVector Face = Wall.GetCenter();
			Face[Axis] = Side % 2 ? Wall.Max[Axis] : Wall.Min[Axis];
			const FQuat Facing = Normal.Rotation().Quaternion();
			auto Mount = [&](const FKCCityAttachment& Spec, float Bottom, float AlongOffset)
			{
				if (!Spec.Mesh || Mounted >= 16) return;
				const FQuat Orient(FVector::UpVector, FMath::DegreesToRadians(Spec.Yaw));
				const FBox Aligned = Spec.Mesh->GetBoundingBox().TransformBy(FTransform(Orient));
				const FVector Size = Aligned.GetSize();
				if (Size.ContainsNaN() || Size.GetMin() <= 0.f || Size.X > 180.f
					|| Size.Y + FMath::Abs(AlongOffset) * 2.f + 100.f > Shape.Size[Along]
					|| Bottom + Size.Z > Wall.Max.Z - 30.f) return;
				FVector Anchor = Face + Normal * 3.f;
				Anchor[Along] += AlongOffset;
				Anchor.Z = Bottom;
				const FVector Pivot(Aligned.Min.X, Aligned.GetCenter().Y, Aligned.Min.Z);
				const FTransform Transform(Facing * Orient, Anchor - Facing.RotateVector(Pivot));
				const FBox Occupied = Spec.Mesh->GetBoundingBox().TransformBy(Transform);
				if (!ClearOfOtherParts(Occupied) || MountedBounds.ContainsByPredicate([&](const FBox& Other) { return Other.Intersect(Occupied); })) return;
				AddDetail(Spec.Mesh, Transform, ByMesh, Into);
				MountedBounds.Add(Occupied);
				++Mounted;
			};
			// Entrances and signs: DressFaces, shared with pack buildings.
			if (!Rules.WallDetails.IsEmpty())
			{
				for (float Offset : { -0.3f, 0.3f })
				{
					Mount(Rules.WallDetails[Picks.RandRange(0, Rules.WallDetails.Num() - 1)],
						Wall.Min.Z + 350.f, Shape.Size[Along] * Offset);
				}
			}
			// Sills, a mid-rise belt and a roof cornice add depth without drawing every storey as separate geometry.
			if (FacadeTrimPiece && Trimmed < 24)
			{
				TArray<double, TInlineAllocator<3>> Bands{ Wall.Min.Z + 320.f };
				if (Shape.Size.Z > 1800.f) Bands.Add(Wall.Min.Z + 1200.f);
				if (Shape.Size.Z > 500.f) Bands.Add(Wall.Max.Z - 30.f);
				for (const double Z : Bands)
				{
					if (Trimmed >= 24) break;
					if (Z >= Wall.Max.Z || Z <= Wall.Min.Z + 50.f) continue;
					FVector Mid = Face + Normal * 20.f, Size(30.f, 30.f, 25.f);
					Mid.Z = Z;
					Size[Along] = Shape.Size[Along] - 20.f;
					const FBox Band(Mid - Size * 0.5, Mid + Size * 0.5);
					if (Size[Along] > 100.f && ClearOfOtherParts(Band))
					{
						AddBox(FacadeTrimPiece, Band, ByMesh, Into);
						++Trimmed;
					}
				}
			}
		}
		if (!Rules.RoofDetails.IsEmpty() && RoofCount < 2)
		{
			UStaticMesh* Mesh = Rules.RoofDetails[Picks.RandRange(0, Rules.RoofDetails.Num() - 1)];
			if (!Mesh) continue;
			const FBox Bounds = Mesh->GetBoundingBox();
			const FVector Size = Bounds.GetSize();
			if (Size.ContainsNaN() || Size.GetMin() <= 0.f || Size.X + 200.f > Shape.Size.X * 0.5f || Size.Y + 200.f > Shape.Size.Y * 0.5f) continue;
			const FVector Target(Wall.GetCenter().X + Shape.Size.X * 0.25, Wall.GetCenter().Y - Shape.Size.Y * 0.25, Wall.Max.Z + 2.f);
			const FTransform Transform(Target - FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z));
			const FBox Occupied = Bounds.TransformBy(Transform);
			const float Free = AKCCityBlockout::FreeHeightAt(GetWorld(), Target, FQuat::Identity, FVector2D(Size) * 0.5, Size.Z + 100.f, this);
			if (Occupied.Max.Z <= Ground.Z + HeightCap - 30.f && Size.Z <= Free && ClearOfOtherParts(Occupied))
			{
				AddDetail(Mesh, Transform, ByMesh, Into);
				++RoofCount;
			}
		}
	}
}

void AKCCityStreamer::DressStreet(const FBox2D& Lot, const FBox2D& Inner, float BaseZ, float HeightCap, const FKCDistrictProfile& Rules,
	TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	const float Width = Inner.Min.X - Lot.Min.X;
	if (!PavementPiece || Width < 100.f) return;
	constexpr float KerbHeight = 12.f, ClearPath = 200.f, CornerGap = 500.f;
	FRandomStream Picks(HashCombine(GetTypeHash(Lot.Min), WorldSeed + 1877));
	// This surface is confined to a built lot, so it cannot seal a terrace ramp opening.
	if (!FMath::IsNearlyEqual(BaseZ, GroundZ, 1.f))
	{
		AddBox(RoadPiece, FBox(FVector(Lot.Min, BaseZ - 4.f), FVector(Lot.Max, BaseZ + 0.5f)), ByMesh, Into);
	}
	for (int32 Side = 0; Side < 4; ++Side)
	{
		const int32 Axis = Side / 2, Along = 1 - Axis;
		const float Sign = Side % 2 ? 1.f : -1.f;
		const double Outer = Side % 2 ? Lot.Max[Axis] : Lot.Min[Axis];
		FVector2D Lo = Lot.Min, Hi = Lot.Max;
		if (Side % 2) Lo[Axis] = Inner.Max[Axis]; else Hi[Axis] = Inner.Min[Axis];
		if (Axis == 1) { Lo.X = Inner.Min.X; Hi.X = Inner.Max.X; }
		AddBox(PavementPiece, FBox(FVector(Lo, BaseZ), FVector(Hi, BaseZ + KerbHeight)), ByMesh, Into);
		const float Length = Lot.GetSize()[Along] - CornerGap * 2.f;
		const int32 Slots = FMath::Clamp(FMath::FloorToInt(Length / 1500.f), 0, 8);
		for (int32 Slot = 0; Slot < Slots; ++Slot)
		{
			UStaticMesh* Mesh = Slot % 2 == 0 ? Rules.StreetLamp.Get()
				: Rules.StreetFurniture.IsEmpty() ? nullptr : Rules.StreetFurniture[Picks.RandRange(0, Rules.StreetFurniture.Num() - 1)].Get();
			if (!Mesh) continue;
			const FBox Bounds = Mesh->GetBoundingBox();
			const FVector Size = Bounds.GetSize();
			if (Size.ContainsNaN() || Size.GetMin() <= 0.f || Size.Z + KerbHeight > HeightCap) continue;
			// Long axis runs along the kerb. Leave a continuous 2 m walking strip beside the building.
			const float Yaw = (Size.X >= Size.Y ? (Along == 0 ? 0.f : 90.f) : (Along == 0 ? 90.f : 0.f)) + (Side % 2 ? 180.f : 0.f);
			const FQuat Rotation(FVector::UpVector, FMath::DegreesToRadians(Yaw));
			const FBox Aligned = Bounds.TransformBy(FTransform(Rotation));
			const FVector Foot = Aligned.GetSize();
			if (Foot[Axis] + ClearPath + 40.f > Width || Foot[Along] > 1000.f) continue;
			FVector Target = FVector(Lot.GetCenter(), BaseZ + KerbHeight);
			Target[Along] = Lot.Min[Along] + CornerGap + Length * (Slot + 0.5f) / Slots;
			Target[Axis] = Outer - Sign * (Foot[Axis] * 0.5 + 20.f);
			const FTransform Transform(Rotation, Target - FVector(Aligned.GetCenter().X, Aligned.GetCenter().Y, Aligned.Min.Z));
			const float Free = AKCCityBlockout::FreeHeightAt(GetWorld(), Target, FQuat::Identity, FVector2D(Foot) * 0.5, HeightCap, this);
			if (Size.Z <= Free) AddDetail(Mesh, Transform, ByMesh, Into);
		}
	}
}

FBox2D AKCCityStreamer::ClipToCorridors(const FBox2D& Box, float Spacing, float Width)
{
	if (Spacing <= 0.f || Width <= 0.f)
	{
		return Box;
	}
	FBox2D Out = Box;
	const float Half = Width * 0.5f;
	// Per axis: the corridor lines next to the box; each one cuts back the side that reaches into it.
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		const float Lo = Box.Min[Axis], Hi = Box.Max[Axis], Mid = (Lo + Hi) * 0.5f;
		for (int32 K = FMath::FloorToInt((Lo - Half) / Spacing); K <= FMath::CeilToInt((Hi + Half) / Spacing); ++K)
		{
			const float Line = K * Spacing;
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

void AKCCityStreamer::BuildEstate(const FBox2D& Lot, float BaseZ, FRandomStream& Rolls, TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*>& ByMesh, FTile& Into)
{
	constexpr float MinLot = 3000.f, Gap = 300.f, Avenue = 1000.f;
	// Every roll is drawn whether or not its piece fits, so one lot's fit never reshuffles the rest.
	const bool bPlaza = Rolls.FRand() < EstatePlazaShare;
	auto Pick = [&Rolls](const TArray<FKCCityAttachment>& From) { const int32 Roll = Rolls.RandRange(0, 9999); return From.Num() > 0 ? &From[Roll % From.Num()] : nullptr; };
	const FKCCityAttachment* Wing = Pick(EstateWings);
	const int32 MainRoll = Rolls.RandRange(0, 9999);
	const int32 SideRolls[2] = { Rolls.RandRange(0, 9999), Rolls.RandRange(0, 9999) };
	const int32 PavilionRoll = Rolls.RandRange(0, 9999);
	if (Lot.GetSize().GetMin() < MinLot)
	{
		return;
	}
	auto LengthOnX = [](const FKCCityAttachment& A) { return FMath::Abs(FMath::Cos(FMath::DegreesToRadians(A.Yaw))) > 0.5f; };
	// (length, depth, height) of a piece once its Yaw has laid its length along X.
	auto Foot = [&](const FKCCityAttachment* A)
	{
		const FVector S = A && A->Mesh ? A->Mesh->GetBoundingBox().GetSize() : FVector::ZeroVector;
		return !A || LengthOnX(*A) ? S : FVector(S.Y, S.X, S.Z);
	};
	// Turn 0 leaves the front facing -Y; Length <= 0 keeps the piece's own length.
	auto Put = [&](const FKCCityAttachment* A, const FVector2D& At, float Turn, float Length)
	{
		if (!A || !A->Mesh)
		{
			return;
		}
		FKCShapePart Part;
		Part.Size = A->Mesh->GetBoundingBox().GetSize();
		if (Length > 0.f)
		{
			(LengthOnX(*A) ? Part.Size.X : Part.Size.Y) = Length;
		}
		Part.Center = FVector(At, Part.Size.Z * 0.5f);
		Part.Yaw = A->Yaw + Turn;
		PlaceParts(MakeArrayView(&Part, 1), FVector(0.f, 0.f, BaseZ), A->Mesh, ByMesh, Into);
	};
	// Wings end to end from From to To, stretched along their length only as much as closes the run.
	const FVector WingFoot = Foot(Wing);
	auto Run = [&](const FVector2D& From, const FVector2D& To, float Turn)
	{
		const float Length = FVector2D::Distance(From, To);
		if (WingFoot.X < 1.f || Length < Gap)
		{
			return;
		}
		const int32 Count = FMath::Max(1, FMath::RoundToInt32(Length / WingFoot.X));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Put(Wing, FMath::Lerp(From, To, (Index + 0.5f) / Count), Turn, Length / Count);
		}
	};
	const float Half = WingFoot.Y * 0.5f;
	const FVector GateFoot = Foot(&EstateGate);
	const double MidX = Lot.GetCenter().X;
	// Fronts face the courtyard; the gate faces out over the -Y edge with wings either side of it.
	Put(&EstateGate, FVector2D(MidX, Lot.Min.Y + GateFoot.Y * 0.5f), 0.f, 0.f);
	Run(FVector2D(Lot.Min.X, Lot.Min.Y + Half), FVector2D(MidX - GateFoot.X * 0.5f, Lot.Min.Y + Half), 180.f);
	Run(FVector2D(MidX + GateFoot.X * 0.5f, Lot.Min.Y + Half), FVector2D(Lot.Max.X, Lot.Min.Y + Half), 180.f);
	Run(FVector2D(Lot.Min.X, Lot.Max.Y - Half), FVector2D(Lot.Max.X, Lot.Max.Y - Half), 0.f);
	Run(FVector2D(Lot.Min.X + Half, Lot.Min.Y + WingFoot.Y), FVector2D(Lot.Min.X + Half, Lot.Max.Y - WingFoot.Y), 90.f);
	Run(FVector2D(Lot.Max.X - Half, Lot.Min.Y + WingFoot.Y), FVector2D(Lot.Max.X - Half, Lot.Max.Y - WingFoot.Y), 270.f);

	const FBox2D Yard = Lot.ExpandBy(-(WingFoot.Y + Gap));
	// The rolled piece if it fits in MaxX by MaxY (length along X), else the next one that does, else none.
	auto Fit = [&](const TArray<FKCCityAttachment>& From, int32 Roll, double MaxX, double MaxY) -> const FKCCityAttachment*
	{
		for (int32 K = 0; K < From.Num(); ++K)
		{
			const FKCCityAttachment* A = &From[(Roll + K) % From.Num()];
			const FVector F = Foot(A);
			if (A->Mesh && F.X <= MaxX && F.Y <= MaxY)
			{
				return A;
			}
		}
		return nullptr;
	};
	// Main hall at the back facing the gate (most yards are too small for the big halls, so the next that fits stands
	// in); a plaza, or a yard no hall fits, gets a pavilion in the middle instead.
	const FKCCityAttachment* Main = bPlaza ? nullptr : Fit(EstateHalls, MainRoll, Yard.GetSize().X, Yard.GetSize().Y - Gap);
	if (!Main)
	{
		Put(Fit(EstatePavilions, PavilionRoll, Yard.GetSize().X, Yard.GetSize().Y), Yard.GetCenter(), 0.f, 0.f);
		return;
	}
	const FVector MainFoot = Foot(Main);
	Put(Main, FVector2D(MidX, Yard.Max.Y - MainFoot.Y * 0.5f), 0.f, 0.f);
	// A hall each side of the avenue in front of it where both fit (turned, so their length runs along Y).
	const double Front = Yard.Max.Y - MainFoot.Y - Gap;
	const double SideWidth = (Yard.GetSize().X - Avenue) * 0.5, SideLength = Front - Yard.Min.Y;
	const FKCCityAttachment* Sides[2] = { Fit(EstateHalls, SideRolls[0], SideLength, SideWidth), Fit(EstateHalls, SideRolls[1], SideLength, SideWidth) };
	if (Sides[0] && Sides[1])
	{
		const FVector A = Foot(Sides[0]), B = Foot(Sides[1]);
		const double Y = (Yard.Min.Y + Front) * 0.5;
		Put(Sides[0], FVector2D(Yard.Min.X + A.Y * 0.5f, Y), 90.f, 0.f);
		Put(Sides[1], FVector2D(Yard.Max.X - B.Y * 0.5f, Y), 270.f, 0.f);
	}
}

void AKCCityStreamer::LoadTile(const FIntPoint& Tile, bool bDetailed)
{
	FTile& Loaded = Tiles.Add(Tile);
	Loaded.bDetailed = bDetailed;
	const FVector2D Center = TileCenter(Tile);
	const int32 Seed = TileSeed(Tile, WorldSeed);
	FRandomStream Picks(Seed + 104729);
	// Lots stop half a street short of the tile edge, so neighbouring tiles meet across a full-width street.
	const FVector2D Half(FMath::Max(1000.f, (TileSize - Layout.StreetWidth) * 0.5f));
	TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*> ByMesh;
	if (bDetailed && RoadPiece)
	{
		// Paint only streamed ground; cut the hand-built areas out instead of covering their floors.
		TArray<FBox2D> Patches{ FBox2D(Center - FVector2D(TileSize * 0.5f), Center + FVector2D(TileSize * 0.5f)) };
		for (const FBox2D& Excluded : Exclusions)
		{
			TArray<FBox2D> Remaining;
			for (const FBox2D& Patch : Patches)
			{
				if (!Patch.Intersect(Excluded))
				{
					Remaining.Add(Patch);
					continue;
				}
				const FVector2D Lo(FMath::Max(Patch.Min.X, Excluded.Min.X), FMath::Max(Patch.Min.Y, Excluded.Min.Y));
				const FVector2D Hi(FMath::Min(Patch.Max.X, Excluded.Max.X), FMath::Min(Patch.Max.Y, Excluded.Max.Y));
				for (const FBox2D& Piece : { FBox2D(Patch.Min, FVector2D(Lo.X, Patch.Max.Y)),
					FBox2D(FVector2D(Hi.X, Patch.Min.Y), Patch.Max),
					FBox2D(FVector2D(Lo.X, Patch.Min.Y), FVector2D(Hi.X, Lo.Y)),
					FBox2D(FVector2D(Lo.X, Hi.Y), FVector2D(Hi.X, Patch.Max.Y)) })
				{
					if (Piece.GetSize().GetMin() > 1.f) Remaining.Add(Piece);
				}
			}
			Patches = MoveTemp(Remaining);
		}
		for (const FBox2D& Patch : Patches)
		{
			AddBox(RoadPiece, FBox(FVector(Patch.Min, GroundZ - 5.f), FVector(Patch.Max, GroundZ + 0.5f)), ByMesh, Loaded);
		}
	}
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
	auto BuildLayer = [&](const FBox2D& Lot, const FKCDistrictProfile& Rules, float BaseZ, float Cap, float Out, bool bSplit, TArray<FBox2D>* Footprints)
	{
		// Reserve the same footprint at both detail levels; approaching a tile must not resize its buildings.
		const float Inset = bEnableDetails ? FMath::Clamp<double>(PavementWidth, 0.f, Lot.GetSize().GetMin() * 0.2) : 0.f;
		const FBox2D Inner = Lot.ExpandBy(-Inset);
		const TConstArrayView<TObjectPtr<UStaticMesh>> Meshes = Rules.Buildings.Num() > 0 ? Rules.Buildings : Buildings;
		const float MinHere = FMath::Max(FMath::Min(Rules.MinHeight, Cap * 0.5f), Rules.MinFill * Cap);
		const float Footprint = FMath::Lerp(1.f, EdgeFootprint, Out) * Rules.Footprint;
		int32 Built = 0;
		// A plot gets a composed shape (L, T, round, ...) or a pack building, per the district's mix.
		auto Place = [&](const FBox2D& Plot)
		{
			FBox2D BuildingPlot = Plot;
			const double YardWidth = FMath::Min<double>(Rules.ServiceYardWidth, Plot.GetSize().Y * 0.3);
			// Through-towers retain their full footprint; small plots retain enough room for a building.
			const bool bYard = bSplit && !Rules.ServiceYardMeshes.IsEmpty() && YardWidth >= 600.f;
			if (bYard)
			{
				BuildingPlot.Max.Y -= YardWidth;
			}
			const bool bShape = Rules.ShapeShare > 0.f && Rules.Shapes.Num() > 0 && Picks.FRand() < Rules.ShapeShare;
			const bool bUp = bShape ? BuildShape(BuildingPlot, BaseZ, Rules, Cap, MinHere, Footprint, Picks, ByMesh, Loaded)
				: BuildPlot(BuildingPlot, BaseZ, Meshes, Rules, Cap, MinHere, Footprint, Picks, ByMesh, Loaded);
			Built += bUp;
			if (bUp && Footprints)
			{
				Footprints->Add(BuildingPlot);
			}
			if (bUp && bYard)
			{
				const FBox2D Yard(FVector2D(Plot.Min.X, BuildingPlot.Max.Y), Plot.Max);
				BuildServiceYard(Yard, BaseZ, Cap, Rules, HashCombine(GetTypeHash(Plot.Min), Seed), ByMesh, Loaded);
			}
		};
		if (!bSplit || Rules.Plots <= 1)
		{
			Place(Inner);
			if (Loaded.bDetailed) DressStreet(Lot, Inner, BaseZ, Cap, Rules, ByMesh, Loaded);
			return Built;
		}
		// Split into a grid of small plots with alleys between (slums, markets, the undercity).
		const FVector2D Step = (Inner.GetSize() + FVector2D(Rules.AlleyWidth)) / Rules.Plots;
		for (int32 X = 0; X < Rules.Plots; ++X)
		{
			for (int32 Y = 0; Y < Rules.Plots; ++Y)
			{
				const FVector2D Min = Inner.Min + Step * FVector2D(X, Y);
				const FBox2D Plot(Min, Min + Step - FVector2D(Rules.AlleyWidth));
				if (Plot.GetSize().GetMin() > 300.f)
				{
					Place(Plot);
				}
			}
		}
		if (Loaded.bDetailed) DressStreet(Lot, Inner, BaseZ, Cap, Rules, ByMesh, Loaded);
		return Built;
	};

	// Pass 1: where every deck in the tile goes. Main streets run along every tile edge, so a deck never meets one in
	// the next tile, and its open edges can be found from this tile alone.
	struct FLotPlan
	{
		FBox2D Lot;
		FVector2D Mid;	// centre of the lot before main-street clipping (its falloff and district are read here)
		FKCDistrictCell Cell;
		bool bSkip = true;
		FBox2D Lower = FBox2D(ForceInit), Upper = FBox2D(ForceInit);
		uint8 LowerOpen = 0, UpperOpen = 0;	// open sides: bit 0 -X, 1 +X, 2 -Y, 3 +Y
	};
	const TArray<FBox2D> Lots = AKCCityBlockout::ComputeLots(Half, Layout, Seed);
	TArray<FLotPlan> Plans;
	Plans.Reserve(Lots.Num());
	for (const FBox2D& Local : Lots)
	{
		FLotPlan& Plan = Plans.AddDefaulted_GetRef();
		const FBox2D Unclipped(Local.Min + Center, Local.Max + Center);
		Plan.Mid = Unclipped.GetCenter();
		Plan.Cell = CellAt(Plan.Mid);
		// Main streets stay open: the lot gives up whatever reaches into a corridor (all of it if it's inside one).
		Plan.Lot = ClipToMainStreets(Unclipped, Zoning);
		Plan.bSkip = !Plan.Lot.bIsValid || Plan.Lot.GetSize().GetMin() < 1000.f || IsExcluded(Plan.Lot);
		if (Plan.bSkip)
		{
			continue;
		}
		// A deck spans the side streets (meeting its neighbour's over the middle) but stops at the main streets;
		// upper decks also stop at the roadway splits.
		const FBox2D Spread = ClipToMainStreets(Plan.Lot.ExpandBy(Layout.Pavement + Layout.StreetWidth * 0.5f), Zoning);
		if (Plan.Cell.bTerrace)
		{
			Plan.Lower = Spread;
		}
		if (Plan.Cell.bUpper)
		{
			Plan.Upper = ClipToCorridors(Spread, Zoning.UpperSplitSpacing, Zoning.UpperSplitWidth);
		}
	}
	// An edge is open where, just past it, no other deck at the same height carries on. Open edges are pulled back to
	// the pavement so nothing hangs over a road that has no deck beyond it.
	auto FindOpen = [&Plans](int32 Self, bool bUpperLayer)
	{
		const FBox2D& R = bUpperLayer ? Plans[Self].Upper : Plans[Self].Lower;
		const float Z = bUpperLayer ? Plans[Self].Cell.UpperDeckHeight : Plans[Self].Cell.DeckHeight;
		// Only decks touching this one at the same height can carry on past its edges.
		TArray<FBox2D, TInlineAllocator<16>> Near;
		const FBox2D Reach = R.ExpandBy(200.f);
		for (int32 i = 0; i < Plans.Num(); ++i)
		{
			const FBox2D& O = bUpperLayer ? Plans[i].Upper : Plans[i].Lower;
			const float OZ = bUpperLayer ? Plans[i].Cell.UpperDeckHeight : Plans[i].Cell.DeckHeight;
			if (i != Self && O.bIsValid && FMath::IsNearlyEqual(OZ, Z, 1.f) && O.Intersect(Reach))
			{
				Near.Add(O);
			}
		}
		auto Covered = [&Near](const FVector2D& P) { return Near.ContainsByPredicate([&P](const FBox2D& O) { return O.IsInside(P); }); };
		uint8 Open = 0;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const int32 Axis = Side / 2;	// the axis the side faces along
			const float Edge = Side % 2 == 0 ? R.Min[Axis] - 100.f : R.Max[Axis] + 100.f;
			const float From = R.Min[1 - Axis], To = R.Max[1 - Axis];
			int32 Samples = 0, Uncovered = 0;
			for (float T = From + 200.f; T < To; T += 400.f)
			{
				FVector2D P;
				P[Axis] = Edge;
				P[1 - Axis] = T;
				++Samples;
				Uncovered += !Covered(P);
			}
			Open |= (Samples > 0 && Uncovered * 2 > Samples) ? (1 << Side) : 0;
		}
		return Open;
	};
	for (int32 i = 0; i < Plans.Num(); ++i)
	{
		Plans[i].LowerOpen = Plans[i].Lower.bIsValid ? FindOpen(i, false) : 0;
		Plans[i].UpperOpen = Plans[i].Upper.bIsValid ? FindOpen(i, true) : 0;
	}
	auto PullBack = [this](FBox2D& R, uint8 Open, const FBox2D& Lot)
	{
		const FBox2D Pavement = Lot.ExpandBy(Layout.Pavement);
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			if (Open & (1 << (Axis * 2)))
			{
				R.Min[Axis] = FMath::Max(R.Min[Axis], Pavement.Min[Axis]);
			}
			if (Open & (1 << (Axis * 2 + 1)))
			{
				R.Max[Axis] = FMath::Min(R.Max[Axis], Pavement.Max[Axis]);
			}
		}
	};
	for (FLotPlan& Plan : Plans)
	{
		if (Plan.Lower.bIsValid)
		{
			PullBack(Plan.Lower, Plan.LowerOpen, Plan.Lot);
		}
		if (Plan.Upper.bIsValid)
		{
			PullBack(Plan.Upper, Plan.UpperOpen, Plan.Lot);
		}
	}

	// Open deck edges waiting for arches: a line (Axis, Line) from From to To, under an edge beam at Top, feet at Foot.
	struct FArchRun { int32 Axis; float Line, From, To, Top, Foot; };
	TArray<FArchRun> ArchRuns;

	// Pass 2: build. Rolls are drawn in the same order as always, so tiles keep their buildings.
	for (const FLotPlan& Plan : Plans)
	{
		const FKCDistrictCell& Cell = Plan.Cell;
		// Walkable levels on this lot: the street, and each deck over it (doors go on every one a building reaches).
		LotLevels.Reset();
		LotLevels.Add(GroundZ);
		if (Cell.bTerrace)
		{
			LotLevels.Add(GroundZ + Cell.DeckHeight);
		}
		if (Cell.bUpper && Plan.Upper.bIsValid)
		{
			LotLevels.Add(GroundZ + Cell.UpperDeckHeight);
		}
		const FBox2D& Lot = Plan.Lot;
		const FKCDistrictProfile& Rules = RulesFor(Cell.Ground);
		// Metropolis falloff: fewer, lower, smaller buildings away from the centre. Every roll here is drawn before any
		// skip so a tile's random sequence never depends on what else is in the level.
		float Out, Chance;
		EvaluateFalloff(Plan.Mid, Out, Chance);
		const bool bBuild = Picks.FRand() < Chance * Rules.Density;
		const float Cap = FMath::Lerp(MaxHeight, EdgeMaxHeight, Out);
		if (!Cell.bTerrace && !Cell.bUpper)
		{
			if (bBuild && Rules.bBuild && !Plan.bSkip)
			{
				BuildLayer(Lot, Rules, GroundZ, FMath::Min(Cap, Rules.MaxHeight), Out, true, nullptr);
			}
			continue;
		}

		// Terraced lot. Rolls first (lower layer's, then upper's, each only for the layers this cell has).
		const bool bLower = Cell.bTerrace, bUpper = Cell.bUpper;
		const FKCDistrictProfile& Top = RulesFor(Cell.Top);
		const bool bTwoLevel = bLower && Picks.FRand() < Zoning.TwoLevelShare;
		const bool bTopBuild = bLower && Picks.FRand() < Chance * Top.Density;
		const bool bRamp = bLower && Picks.FRand() < Zoning.RampShare;
		const FKCDistrictProfile& UpTop = RulesFor(Cell.UpperTop);
		const bool bUpThrough = bUpper && Picks.FRand() < Zoning.UpperThroughShare;
		const bool bUpTopBuild = bUpper && Picks.FRand() < Chance * UpTop.Density;
		const bool bUpRamp = bUpper && Picks.FRand() < Zoning.RampShare;
		if (Plan.bSkip)
		{
			continue;
		}

		const float LowerDeckTop = GroundZ + Cell.DeckHeight;
		const float UpperDeckTop = GroundZ + Cell.UpperDeckHeight;
		const float UpperBottom = bUpper ? UpperDeckTop - UpperDeckThickness : TNumericLimits<float>::Max();
		// Height a layer standing on Base may use: its own limit, and never into the upper deck.
		auto Room = [&](float Base, float Limit) { return FMath::Min(Limit, UpperBottom - Base - 100.f); };
		// A deck Thick deep over Area with its top at DeckTopZ. As a stairwell it keeps only the ring around the lot, and a
		// ramp climbs to it from FromZ; returns whether it became one (only when the deck surrounds the whole lot).
		auto LayDeck = [&](const FBox2D& Area, float DeckTopZ, float Thick, bool bStairwell, float FromZ)
		{
			const float Z0 = DeckTopZ - Thick;
			const bool bRing = bStairwell && Area.Min.X <= Lot.Min.X && Area.Min.Y <= Lot.Min.Y && Area.Max.X >= Lot.Max.X && Area.Max.Y >= Lot.Max.Y;
			if (!bRing)
			{
				AddBox(Deck, FBox(FVector(Area.Min, Z0), FVector(Area.Max, DeckTopZ)), ByMesh, Loaded);
				return false;
			}
			AddBox(Deck, FBox(FVector(Area.Min, Z0), FVector(Area.Max.X, Lot.Min.Y, DeckTopZ)), ByMesh, Loaded);
			AddBox(Deck, FBox(FVector(Area.Min.X, Lot.Max.Y, Z0), FVector(Area.Max, DeckTopZ)), ByMesh, Loaded);
			AddBox(Deck, FBox(FVector(Area.Min.X, Lot.Min.Y, Z0), FVector(Lot.Min.X, Lot.Max.Y, DeckTopZ)), ByMesh, Loaded);
			AddBox(Deck, FBox(FVector(Lot.Max.X, Lot.Min.Y, Z0), FVector(Area.Max.X, Lot.Max.Y, DeckTopZ)), ByMesh, Loaded);
			TArray<FKCShapePart> Ramp;
			ComposeRamp(Lot.GetSize(), DeckTopZ - FromZ, 30.f, Ramp);
			PlaceParts(Ramp, FVector(Lot.GetCenter(), FromZ), Deck, ByMesh, Loaded);
			return true;
		};
		// Open edges, built like the hand-built terraces: an edge beam under the deck, a railing on top (panels no longer
		// than the railing piece) and an arch spanning the edge, its feet on whatever is below at the edge's ends.
		auto Edges = [&](const FBox2D& Area, uint8 Open, float DeckTopZ, float Thick, TFunctionRef<float(const FVector2D&)> BaseAt)
		{
			for (int32 Side = 0; Side < 4; ++Side)
			{
				if (!(Open & (1 << Side)))
				{
					continue;
				}
				const int32 Axis = Side / 2;
				const bool bMax = Side % 2 == 1;
				const float Edge = bMax ? Area.Max[Axis] : Area.Min[Axis];
				const float From = Area.Min[1 - Axis], To = Area.Max[1 - Axis];
				const float Inward = bMax ? -1.f : 1.f;
				const float BeamBottom = DeckTopZ - Thick - EdgeBeamDepth;
				// Edge beam: 60 cm wide, just inside the edge.
				FVector BeamMin, BeamMax;
				BeamMin[Axis] = FMath::Min(Edge, Edge + Inward * 60.f);
				BeamMax[Axis] = FMath::Max(Edge, Edge + Inward * 60.f);
				BeamMin[1 - Axis] = From;
				BeamMax[1 - Axis] = To;
				BeamMin.Z = BeamBottom;
				BeamMax.Z = DeckTopZ - Thick;
				AddBox(Deck, FBox(BeamMin, BeamMax), ByMesh, Loaded);
				if (ArchPiece)
				{
					// Arches are laid after all lots, once edges in line are joined into long runs (see below).
					FVector2D EndA, EndB;
					EndA[Axis] = EndB[Axis] = Edge + Inward * ArchDepth * 0.5f;
					EndA[1 - Axis] = From;
					EndB[1 - Axis] = To;
					ArchRuns.Add({ Axis, Edge + Inward * ArchDepth * 0.5f, From, To, BeamBottom, FMath::Max(BaseAt(EndA), BaseAt(EndB)) });
				}
				if (!RailingPiece)
				{
					continue;
				}
				const float PanelLength = RailingPiece->GetBoundingBox().GetSize().X;
				const int32 Panels = FMath::Max(1, FMath::CeilToInt((To - From) / PanelLength));
				const float Step = (To - From) / Panels;
				TArray<FKCShapePart> Rail;
				for (int32 P = 0; P < Panels; ++P)
				{
					FKCShapePart& Part = Rail.AddDefaulted_GetRef();
					Part.Center[Axis] = Edge + Inward * 5.f;
					Part.Center[1 - Axis] = From + Step * (P + 0.5f);
					Part.Center.Z = DeckTopZ + RailingHeight * 0.5f;
					Part.Size = FVector(Step, 6.f, RailingHeight);
					Part.Yaw = Axis == 0 ? 90.f : 0.f;	// panels run along the edge
				}
				PlaceParts(Rail, FVector::ZeroVector, RailingPiece, ByMesh, Loaded);
			}
		};
		// A lot whose deck nothing else carries (no building under it, not a stairwell) gets one pier at its centre.
		auto Pier = [&](float Bottom, bool bCarried, float BaseZ)
		{
			const FVector2D C = Lot.GetCenter();
			const FVector2D W(PierWidth * 0.5f);
			if (!bCarried && Bottom - BaseZ > 100.f)
			{
				AddBox(Deck, FBox(FVector(C - W, BaseZ), FVector(C + W, Bottom)), ByMesh, Loaded);
			}
		};
		// One building from Base up through a deck at DeckHeightAbove (relative to Base) to at least 10 m over it.
		// bUnderUpper: a lower-terrace two-level building still stops under an upper deck.
		auto BuildThrough = [&](const FKCDistrictProfile& Profile, float Base, float DeckHeightAbove, TArray<FBox2D>* Footprints, bool bUnderUpper)
		{
			FKCDistrictProfile Through = Profile;
			Through.MinHeight = DeckHeightAbove + 1000.f;
			Through.MinFill = 0.f;
			const float Limit = DeckHeightAbove + FMath::Min(Cap, Profile.MaxHeight);
			return BuildLayer(Lot, Through, Base, bUnderUpper ? Room(Base, Limit) : Limit, Out, false, Footprints);
		};

		float Base = GroundZ;		// street level of the layer under the upper deck
		bool bBaseFree = true;		// false when a ramp or through-building already fills the lot there
		bool bLowerStair = false;
		TArray<FBox2D> OnGround;	// buildings standing on the ground (carry the lower deck)
		TArray<FBox2D> UnderUpper;	// buildings standing directly under the upper deck (carry it)
		if (bLower)
		{
			bLowerStair = LayDeck(Plan.Lower, LowerDeckTop, DeckThickness, bRamp, GroundZ);
			if (bLowerStair)
			{
				bBaseFree = false;
			}
			else if (bTwoLevel && Top.bBuild)
			{
				// Two street levels: ground and deck. Under an upper deck it stops below that.
				if (BuildThrough(Top, GroundZ, Cell.DeckHeight, &OnGround, true) > 0)
				{
					UnderUpper.Add(Lot);
				}
				bBaseFree = false;
			}
			else if (Rules.bBuild)
			{
				// The undercity is always packed in: like the hand-built terraces, its buildings carry the deck.
				const float Headroom = Cell.DeckHeight - DeckThickness - 100.f;
				BuildLayer(Lot, Rules, GroundZ, FMath::Min(Headroom, Rules.MaxHeight), Out, true, &OnGround);
			}
			Edges(Plan.Lower, Plan.LowerOpen, LowerDeckTop, DeckThickness, [this](const FVector2D&) { return GroundZ; });
			Pier(LowerDeckTop - DeckThickness, OnGround.Num() > 0 || bLowerStair, GroundZ);
			Base = LowerDeckTop;
		}

		// The layer on Base (the ground district, or the lower terrace's top), unless the upper layer's ramp or
		// through-tower takes the lot there.
		// Family estate: a park-topped terrace is a walled compound, with the odd core tower among the courtyards.
		const bool bEstateLower = bLower && Cell.Top == EKCDistrict::Park && EstateHalls.Num() > 0;
		auto Estate = [&](const FBox2D& Area, float AtZ, float Limit)
		{
			FRandomStream Rolls(HashCombine(GetTypeHash(Area.Min), Seed));
			if (Rolls.FRand() < EstateTowerShare)
			{
				BuildLayer(Area, RulesFor(EKCDistrict::Core), AtZ, Limit, Out, false, nullptr);
			}
			else
			{
				BuildEstate(Area, AtZ, Rolls, ByMesh, Loaded);
			}
		};
		const bool bUpperClaims = bUpper && bBaseFree && (bUpThrough || bUpRamp);
		if (bBaseFree && !bUpperClaims)
		{
			const FKCDistrictProfile& Here = bLower ? Top : Rules;
			if (bEstateLower)
			{
				Estate(Lot, Base, Room(Base, FMath::Min(Cap, RulesFor(EKCDistrict::Core).MaxHeight)));
			}
			else if ((bLower ? bTopBuild : bBuild) && Here.bBuild)
			{
				BuildLayer(Lot, Here, Base, Room(Base, FMath::Min(Cap, Here.MaxHeight)), Out, true, &UnderUpper);
			}
		}

		if (bUpper && Plan.Upper.bIsValid)
		{
			const bool bUpStair = LayDeck(Plan.Upper, UpperDeckTop, UpperDeckThickness, bUpRamp && bBaseFree, Base);
			bool bThroughBuilt = false;
			if (!bUpStair && bUpThrough && bBaseFree && UpTop.bBuild)
			{
				bThroughBuilt = BuildThrough(UpTop, Base, UpperDeckTop - Base, &UnderUpper, false) > 0;
			}
			// Upper arches and piers stand on the lower deck where there is one under them, otherwise on the ground.
			auto UpperBaseAt = [&](const FVector2D& P) { return bLower && Plan.Lower.IsInside(P) && !(bLowerStair && Lot.IsInside(P)) ? LowerDeckTop : GroundZ; };
			Edges(Plan.Upper, Plan.UpperOpen, UpperDeckTop, UpperDeckThickness, UpperBaseAt);
			Pier(UpperBottom, UnderUpper.Num() > 0 || bUpStair || bLowerStair, UpperBaseAt(Lot.GetCenter()));
			// The upper district on the part of the deck over this lot.
			const FBox2D UpLot(FVector2D(FMath::Max(Lot.Min.X, Plan.Upper.Min.X), FMath::Max(Lot.Min.Y, Plan.Upper.Min.Y)),
				FVector2D(FMath::Min(Lot.Max.X, Plan.Upper.Max.X), FMath::Min(Lot.Max.Y, Plan.Upper.Max.Y)));
			if (!bUpStair && !bThroughBuilt && Cell.UpperTop == EKCDistrict::Park && EstateHalls.Num() > 0)
			{
				Estate(UpLot, UpperDeckTop, FMath::Min(Cap, RulesFor(EKCDistrict::Core).MaxHeight));
			}
			else if (!bUpStair && !bThroughBuilt && bUpTopBuild && UpTop.bBuild && UpLot.GetSize().GetMin() > 1000.f)
			{
				BuildLayer(UpLot, UpTop, UpperDeckTop, FMath::Min(Cap, UpTop.MaxHeight), Out, true, nullptr);
			}
		}
	}

	// Arches, like the hand-built terraces': edges in one line under the same beam height are joined into a run, and
	// each run is spanned by as few arches as ArchMaxSpan allows, standing on the highest foot along the run.
	ArchRuns.Sort([](const FArchRun& A, const FArchRun& B)
	{
		return A.Axis != B.Axis ? A.Axis < B.Axis : A.Line != B.Line ? A.Line < B.Line : A.Top != B.Top ? A.Top < B.Top : A.From < B.From;
	});
	for (int32 i = 0; i < ArchRuns.Num();)
	{
		FArchRun Run = ArchRuns[i++];
		while (i < ArchRuns.Num() && ArchRuns[i].Axis == Run.Axis && FMath::IsNearlyEqual(ArchRuns[i].Line, Run.Line, 1.f)
			&& FMath::IsNearlyEqual(ArchRuns[i].Top, Run.Top, 1.f) && ArchRuns[i].From <= Run.To + 1.f)
		{
			Run.To = FMath::Max(Run.To, ArchRuns[i].To);
			Run.Foot = FMath::Max(Run.Foot, ArchRuns[i].Foot);
			++i;
		}
		if (Run.Top - Run.Foot <= 100.f)
		{
			continue;
		}
		const int32 Spans = FMath::Max(1, FMath::CeilToInt((Run.To - Run.From) / ArchMaxSpan));
		const float Span = (Run.To - Run.From) / Spans;
		TArray<FKCShapePart> Arches;
		for (int32 S = 0; S < Spans; ++S)
		{
			FKCShapePart& Arch = Arches.AddDefaulted_GetRef();
			Arch.Center[Run.Axis] = Run.Line;
			Arch.Center[1 - Run.Axis] = Run.From + Span * (S + 0.5f);
			Arch.Center.Z = (Run.Foot + Run.Top) * 0.5f;
			Arch.Size = FVector(Span, ArchDepth, Run.Top - Run.Foot);
			Arch.Yaw = Run.Axis == 0 ? 90.f : 0.f;	// spans along the edge
		}
		PlaceParts(Arches, FVector::ZeroVector, ArchPiece, ByMesh, Loaded);
	}

	BuildTransit(Tile, ByMesh, Loaded);
	BuildSkySigns(Tile, ByMesh, Loaded);
	BuildLaneGates(Tile, ByMesh, Loaded);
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
		// Window materials that should light at night get the city's shared dynamic copy (kept when pooled).
		const TArray<FStaticMaterial>& Slots = Mesh->GetStaticMaterials();
		for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
		{
			if (UMaterialInstanceDynamic* Glow = NightGlowFor(Slots[Slot].MaterialInterface))
			{
				Part->SetMaterial(Slot, Glow);
			}
		}
		Part->RegisterComponent();
	}
	InUse.Add(Part);
	return Part;
}

void AKCCityStreamer::ApplyNightGlow(float Night)
{
	LastNight = Night;
	for (const TPair<TObjectPtr<UMaterialInterface>, TObjectPtr<UMaterialInstanceDynamic>>& Pair : NightGlows)
	{
		if (Pair.Value)
		{
			Pair.Value->SetScalarParameterValue(NightGlowParameter, NightGlowAmount * Night);
		}
	}
}
