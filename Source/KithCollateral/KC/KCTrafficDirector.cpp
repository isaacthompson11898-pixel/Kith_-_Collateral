#include "KC/KCTrafficDirector.h"

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "KC/KCCityBlockout.h"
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
	for (AStaticMeshActor* Actor : Found)
	{
		FVector Origin, Extent;
		Actor->GetActorBounds(false, Origin, Extent);
		// Clearance: half the vehicle's largest dimension (the box diagonal is too fussy for a dense city).
		const float Radius = Extent.GetMax();
		FVehicle V;
		V.Actor = Actor;
		FString Why;
		if (!BuildRoute(V, Radius, Stream, Why))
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
	UE_LOG(LogTemp, Display, TEXT("KC traffic: %d of %d vehicles flying"), Vehicles.Num(), Found.Num());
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
