#include "KC/KCTrafficDirector.h"

#include "KC/KCCityTuning.h"

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "KC/KCCityBlockout.h"
#include "KC/KCCityStreamer.h"
#include "KC/KCShipPawn.h"

AKCTrafficDirector::AKCTrafficDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	VehiclePawnClass = AKCShipPawn::StaticClass();
#if WITH_EDITORONLY_DATA
	bIsSpatiallyLoaded = false;
#endif
}

FVector AKCTrafficDirector::EvaluateLoop(const TArray<FVector>& Points, int32 Seg, float T)
{
	const int32 N = Points.Num();
	const FVector& P0 = Points[(Seg - 1 + N) % N];
	const FVector& P1 = Points[Seg % N];
	const FVector& P2 = Points[(Seg + 1) % N];
	const FVector& P3 = Points[(Seg + 2) % N];
	// Uniform Catmull-Rom: passes through every waypoint with a smooth tangent.
	const float T2 = T * T, T3 = T2 * T;
	return 0.5f * ((2.f * P1) + (-P0 + P2) * T + (2.f * P0 - 5.f * P1 + 4.f * P2 - P3) * T2 + (-P0 + 3.f * P1 - 3.f * P2 + P3) * T3);
}

void AKCTrafficDirector::SkywayLoop(int32 KX, int32 KY, int32 W, int32 H, float Spacing, float Height, float LaneOffset, float Step, TArray<FVector>& Out)
{
	Out.Reset();
	const FVector2D Corners[4] = { FVector2D(KX, KY) * Spacing, FVector2D(KX + W, KY) * Spacing, FVector2D(KX + W, KY + H) * Spacing, FVector2D(KX, KY + H) * Spacing };
	// Right of travel direction D is (-D.Y, D.X) (X forward, Y right); each leg runs LaneOffset to its right.
	auto Right = [](const FVector2D& D) { return FVector2D(-D.Y, D.X); };
	for (int32 i = 0; i < 4; ++i)
	{
		const FVector2D A = Corners[i], B = Corners[(i + 1) % 4], Prev = Corners[(i + 3) % 4];
		const FVector2D In = (A - Prev).GetSafeNormal(), Dir = (B - A).GetSafeNormal();
		// The corner where the offset lanes in and out meet, then points down the street.
		Out.Emplace(A + (Right(In) + Right(Dir)) * LaneOffset, Height);
		const float Length = FVector2D::Distance(A, B);
		const int32 Steps = FMath::Max(1, FMath::RoundToInt(Length / FMath::Max(Step, 100.f)));
		for (int32 s = 1; s < Steps; ++s)
		{
			Out.Emplace(A + Dir * (Length * s / Steps) + Right(Dir) * LaneOffset, Height);
		}
	}
}

bool AKCTrafficDirector::BuildSkywayRoute(FVehicle& V, float Radius, FRandomStream& Stream) const
{
	float Spacing = SkywaySpacing, Lane = LaneOffset;
	TArray<float> Heights = SkywayHeights;
	float GroundZ = 0.f;
	// One source of truth for the lanes: the city streamer's main streets and air-traffic sign heights.
	for (TActorIterator<AKCCityStreamer> It(GetWorld()); It; ++It)
	{
		Spacing = It->Zoning.MainStreetSpacing;
		Lane = It->SkywayLaneOffset;
		Heights = It->SkySignHeights;
		GroundZ = It->GroundZ;
		break;
	}
	if (Spacing <= 0.f || Heights.IsEmpty())
	{
		return false;
	}
	const FVector Parked = V.Actor->GetActorLocation();
	const FVector Lift = Parked + FVector(0.f, 0.f, 3000.f);
	if (!IsClear(Parked + FVector(0, 0, Radius + 200.f), Lift, Radius))
	{
		return false;
	}
	for (int32 Attempt = 0; Attempt < 24; ++Attempt)
	{
		// A block of streets within a few kilometres (wide enough to reach past a hand-built core).
		const int32 W = Stream.RandRange(1, 3), H = Stream.RandRange(1, 3);
		const int32 KX = FMath::FloorToInt(Parked.X / Spacing) + Stream.RandRange(-6, 5);
		const int32 KY = FMath::FloorToInt(Parked.Y / Spacing) + Stream.RandRange(-6, 5);
		TArray<FVector> Loop;
		SkywayLoop(KX, KY, W, H, Spacing, GroundZ + Heights[Stream.RandRange(0, Heights.Num() - 1)], Lane, 25000.f, Loop);
		bool bClear = true;
		for (int32 i = 0; bClear && i < Loop.Num(); ++i)
		{
			bClear = IsClear(Loop[i], Loop[(i + 1) % Loop.Num()], Radius);
		}
		if (!bClear)
		{
			continue;
		}
		// Way in: up to a cruising height clear of whatever it parked under or among (lift-off height, then the
		// altitude bands), across to above the lane, then straight down the open street into it.
		TArray<double> Cruise = { Lift.Z };
		for (const FVector2D& Band : AltitudeBands)
		{
			if (Band.Y > Lift.Z)
			{
				Cruise.Add(FMath::Max(Lift.Z, double(Band.X + Band.Y) * 0.5));
			}
		}
		for (const double Z : Cruise)
		{
			const FVector Up(Lift.X, Lift.Y, Z), Above(Loop[0].X, Loop[0].Y, FMath::Max(Z, Loop[0].Z));
			if (IsClear(Lift, Up, Radius) && IsClear(Up, Above, Radius) && IsClear(Above, Loop[0], Radius))
			{
				V.Approach = { Up, Above, Loop[0] };
				V.Loop = MoveTemp(Loop);
				V.ClimbTarget = Lift;
				return true;
			}
		}
	}
	return false;
}

bool AKCTrafficDirector::IsClear(const FVector& From, const FVector& To, float Radius) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KCTrafficRoute), false, this);
	for (const TWeakObjectPtr<AActor>& Ignore : IgnoreActors)
	{
		Params.AddIgnoredActor(Ignore.Get());
	}
	FHitResult Hit;
	const bool bHit = GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(Radius), Params);
	// Starting tucked against a wall (e.g. a parking bay) isn't a blocked path; something ahead is.
	return !bHit || Hit.bStartPenetrating;
}

bool AKCTrafficDirector::BuildRoute(FVehicle& V, float Radius, FRandomStream& Stream, FString& OutWhy) const
{
	OutWhy = TEXT("no altitude band above it");
	const FVector Parked = V.Actor->GetActorLocation();
	// Bands above where it's parked, nearest first is the safest climb; pick randomly among the reachable ones.
	TArray<int32> Bands;
	for (int32 i = 0; i < AltitudeBands.Num(); ++i)
	{
		if (AltitudeBands[i].Y > Parked.Z)
		{
			Bands.Add(i);
		}
	}
	while (Bands.Num() > 0)
	{
		const int32 Pick = Stream.RandRange(0, Bands.Num() - 1);
		const FVector2D Band = AltitudeBands[Bands[Pick]];
		Bands.RemoveAt(Pick);
		const FVector Climb(Parked.X, Parked.Y, FMath::Max(Parked.Z + 3000.f, Stream.FRandRange(Band.X, Band.Y)));
		if (!IsClear(Parked + FVector(0, 0, Radius + 200.f), Climb, Radius))
		{
			OutWhy = TEXT("climb off the pad is blocked");
			continue;
		}
		OutWhy = TEXT("no clear loop at its band");
		// Grow a loop from the climb point; every leg (including the closing one) must be clear.
		for (int32 Attempt = 0; Attempt < 12; ++Attempt)
		{
			TArray<FVector> Loop = { Climb };
			const int32 Want = Stream.RandRange(MinWaypoints, MaxWaypoints);
			for (int32 Tries = 0; Loop.Num() < Want && Tries < Want * 25; ++Tries)
			{
				const FVector Candidate(Stream.FRandRange(Area.Min.X, Area.Max.X), Stream.FRandRange(Area.Min.Y, Area.Max.Y), Stream.FRandRange(Band.X, Band.Y));
				if (IsClear(Loop.Last(), Candidate, Radius))
				{
					Loop.Add(Candidate);
				}
			}
			if (Loop.Num() >= 3 && IsClear(Loop.Last(), Loop[0], Radius))
			{
				V.Loop = MoveTemp(Loop);
				V.ClimbTarget = Climb;
				return true;
			}
		}
	}
	return false;
}

void AKCTrafficDirector::BeginPlay()
{
	Super::BeginPlay();
	if (Tuning)
	{
		Tuning->ApplyTo(this);
	}
	UWorld* World = GetWorld();

	Area = RouteArea;
	if (!Area.IsValid)
	{
		for (TActorIterator<AKCCityBlockout> It(World); It; ++It)
		{
			const FTransform& T = It->GetActorTransform();
			const FVector E(It->AreaExtent, 0.f);
			Area += FBox(T.TransformPosition(-E), T.TransformPosition(E));
		}
	}
	if (!Area.IsValid)
	{
		return;
	}

	// Collect the traffic first so routes ignore the other vehicles.
	TArray<AStaticMeshActor*> Found;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		const UStaticMesh* Mesh = It->GetStaticMeshComponent()->GetStaticMesh();
		if (Mesh && MeshNameContains.ContainsByPredicate([Mesh](const FString& Part) { return Mesh->GetName().Contains(Part); }))
		{
			Found.Add(*It);
			IgnoreActors.Add(*It);
		}
	}

	FRandomStream Stream(Seed);
	int32 OnSkyways = 0;
	for (AStaticMeshActor* Actor : Found)
	{
		FVector Origin, Extent;
		Actor->GetActorBounds(false, Origin, Extent);
		// Clearance: half the vehicle's largest dimension (the box diagonal is too fussy for a dense city).
		const float Radius = Extent.GetMax();
		FVehicle V;
		V.Actor = Actor;
		FString Why;
		const bool bSkyway = Stream.FRand() < SkywayShare && BuildSkywayRoute(V, Radius, Stream);
		OnSkyways += bSkyway;
		if (!bSkyway && !BuildRoute(V, Radius, Stream, Why))
		{
			UE_LOG(LogTemp, Display, TEXT("KC traffic: %s stays parked (%s)"), *Actor->GetActorNameOrLabel(), *Why);
			continue;
		}
		// Big ships cruise slower than cars.
		V.Speed = FMath::GetMappedRangeValueClamped(FVector2D(300.f, 1500.f), FVector2D(SmallVehicleSpeed, LargeVehicleSpeed), Radius) * Stream.FRandRange(0.85f, 1.15f);
		V.NoseYaw = NoseYawFor(Actor);
		Actor->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		Vehicles.Add(V);
	}
	UE_LOG(LogTemp, Display, TEXT("KC traffic: %d of %d vehicles flying, %d on skyway lanes"), Vehicles.Num(), Found.Num(), OnSkyways);
}

float AKCTrafficDirector::NoseYawFor(const AActor* Vehicle) const
{
	const UStaticMeshComponent* Mesh = Vehicle ? Vehicle->FindComponentByClass<UStaticMeshComponent>() : nullptr;
	const float* Nose = Mesh && Mesh->GetStaticMesh() ? MeshNoseYaw.Find(Mesh->GetStaticMesh()->GetFName()) : nullptr;
	return Nose ? *Nose : 0.f;
}

AActor* AKCTrafficDirector::FindVehicleNear(const FVector& Location, float Range) const
{
	AActor* Best = nullptr;
	float BestDistSq = FMath::Square(Range);
	for (const TWeakObjectPtr<AActor>& Weak : IgnoreActors)
	{
		AActor* Vehicle = Weak.Get();
		// Already wrapped in a pilot shell: the shell itself is boarded instead.
		if (!Vehicle || Vehicle->GetAttachParentActor())
		{
			continue;
		}
		FVector Origin, Extent;
		Vehicle->GetActorBounds(false, Origin, Extent);
		const float DistSq = FBox(Origin - Extent, Origin + Extent).ComputeSquaredDistanceToPoint(Location);
		if (DistSq <= BestDistSq)
		{
			Best = Vehicle;
			BestDistSq = DistSq;
		}
	}
	return Best;
}

AKCShipPawn* AKCTrafficDirector::MakePilotable(AActor* Vehicle)
{
	if (!Vehicle || !VehiclePawnClass || Vehicle->GetAttachParentActor())
	{
		return nullptr;
	}
	// Out of traffic for good: from now on the player (or nobody) flies it.
	Vehicles.RemoveAll([Vehicle](const FVehicle& V) { return V.Actor.Get() == Vehicle; });
	Vehicle->GetRootComponent()->SetMobility(EComponentMobility::Movable);

	// Position and rotation only: a scaled vehicle must not scale the shell (camera, hull fit, flight frame).
	const FTransform ShellTransform(Vehicle->GetActorQuat(), Vehicle->GetActorLocation());
	AKCShipPawn* Shell = GetWorld()->SpawnActorDeferred<AKCShipPawn>(VehiclePawnClass, ShellTransform);
	Shell->NoseYaw = NoseYawFor(Vehicle);
	Shell->bBoardAnywhere = true;
	Shell->bCameraFromSize = true;
	Shell->StreamingRangeOverride = 0.f; // the level's own ship already set it
	Shell->FinishSpawning(ShellTransform);
	Vehicle->AttachToComponent(Shell->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
	Shell->RefitHull();
	return Shell;
}

void AKCTrafficDirector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	for (FVehicle& V : Vehicles)
	{
		AActor* Actor = V.Actor.Get();
		if (!Actor)
		{
			continue;
		}
		const FVector From = Actor->GetActorLocation();
		FVector To;
		if (V.bClimbing)
		{
			// Straight up off the pad at half cruise speed, then join the loop at its first point.
			To = FMath::VInterpConstantTo(From, V.ClimbTarget, DeltaTime, V.Speed * 0.5f);
			V.bClimbing = !To.Equals(V.ClimbTarget, 10.f);
			Actor->SetActorLocation(To);
			continue;
		}
		if (!V.Approach.IsEmpty())
		{
			// Skyways: across to above the lane's first point, then down into it, nose along the way it moves.
			To = FMath::VInterpConstantTo(From, V.Approach[0], DeltaTime, V.Speed);
			const FVector Dir = (V.Approach[0] - From).GetSafeNormal2D();
			if (To.Equals(V.Approach[0], 10.f))
			{
				V.Approach.RemoveAt(0);
			}
			const FQuat Facing = Dir.IsNearlyZero() ? Actor->GetActorQuat() : FRotator(0.f, Dir.Rotation().Yaw, 0.f).Quaternion() * FRotator(0.f, V.NoseYaw, 0.f).Quaternion().Inverse();
			Actor->SetActorLocationAndRotation(To, Facing);
			continue;
		}

		// Advance along the loop at roughly constant speed.
		const float SegLength = FMath::Max(100.f, FVector::Dist(V.Loop[V.Seg], V.Loop[(V.Seg + 1) % V.Loop.Num()]));
		V.T += V.Speed * DeltaTime / SegLength;
		while (V.T >= 1.f)
		{
			V.T -= 1.f;
			V.Seg = (V.Seg + 1) % V.Loop.Num();
		}
		To = EvaluateLoop(V.Loop, V.Seg, V.T);

		// Face the direction of travel (nose offset per mesh), level-ish pitch, bank into turns.
		const FVector Dir = (To - From).GetSafeNormal();
		if (Dir.IsNearlyZero())
		{
			continue;
		}
		const FRotator Heading = Dir.Rotation();
		const float YawRate = FMath::FindDeltaAngleDegrees(Actor->GetActorRotation().Yaw + V.NoseYaw, Heading.Yaw) / FMath::Max(DeltaTime, KINDA_SMALL_NUMBER);
		V.Bank = FMath::FInterpTo(V.Bank, FMath::Clamp(YawRate * 0.5f, -MaxBank, MaxBank), DeltaTime, 2.f);
		// Pitch and bank are about the nose, so build the nose frame and remove the mesh's nose offset.
		const FQuat NoseFrame = FRotator(FMath::Clamp(Heading.Pitch, -15.f, 15.f), Heading.Yaw, V.Bank).Quaternion();
		Actor->SetActorLocationAndRotation(To, NoseFrame * FRotator(0.f, V.NoseYaw, 0.f).Quaternion().Inverse());
	}
}
