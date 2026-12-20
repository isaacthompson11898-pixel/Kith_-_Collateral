#include "Misc/AutomationTest.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "KC/KCCityBlockout.h"
#include "KC/KCCityStreamer.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerTilesTest, "KithCollateral.Streamer.Tiles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerTilesTest::RunTest(const FString& Parameters)
{
	const FBox2D Area(FVector2D(-500000.f), FVector2D(500000.f));
	const TArray<FIntPoint> Tiles = AKCCityStreamer::TilesAround(FVector2D(0.f), 250000.f, 100000.f, Area);
	TestTrue(TEXT("a 2.5 km radius covers about 20 one-km tiles"), Tiles.Num() >= 16 && Tiles.Num() <= 24);
	TestTrue(TEXT("nearest first"), Tiles.Num() > 0 && FMath::Abs(Tiles[0].X + 0.5f) < 1.f && FMath::Abs(Tiles[0].Y + 0.5f) < 1.f);
	TestEqual(TEXT("nothing outside the playable area"), AKCCityStreamer::TilesAround(FVector2D(480000.f, 0.f), 250000.f, 100000.f, Area)
		.FilterByPredicate([](const FIntPoint& T) { return T.X >= 5; }).Num(), 0);
	TestEqual(TEXT("a tile's seed never changes"), AKCCityStreamer::TileSeed(FIntPoint(3, -7), 1), AKCCityStreamer::TileSeed(FIntPoint(3, -7), 1));
	TestNotEqual(TEXT("neighbours differ"), AKCCityStreamer::TileSeed(FIntPoint(3, -7), 1), AKCCityStreamer::TileSeed(FIntPoint(3, -6), 1));
	return true;
}

namespace
{
	/** Sum of streamed instance positions: equal sums after a reload mean the same buildings came back. */
	FVector InstanceSum(const AKCCityStreamer* Streamer, const FBox2D& Region, int32& OutCount, bool& bAllInside, bool& bAllOut, const FBox2D& Inside, const FBox2D& Keepout)
	{
		FVector Sum = FVector::ZeroVector;
		OutCount = 0;
		for (const UActorComponent* Comp : Streamer->GetComponents())
		{
			const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
			for (int32 i = 0; Part && i < Part->GetInstanceCount(); ++i)
			{
				FTransform Xf;
				Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
				const FVector2D P(Part->GetStaticMesh()->GetBoundingBox().TransformBy(Xf).GetCenter());
				bAllInside &= Inside.IsInside(P);
				bAllOut &= !Keepout.IsInside(P);
				if (Region.IsInside(P))
				{
					Sum += Xf.GetLocation();
					++OutCount;
				}
			}
		}
		return Sum;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerWorldTest, "KithCollateral.Streamer.LoadUnload",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerWorldTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	AStaticMeshActor* Ground = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -50.f), FRotator::ZeroRotator);
	Ground->GetStaticMeshComponent()->SetStaticMesh(Cube);
	Ground->SetActorScale3D(FVector(20000.f, 20000.f, 1.f));

	// A hand-built blockout area in the middle that the streamer must leave alone.
	AKCCityBlockout* Core = World->SpawnActor<AKCCityBlockout>(FVector::ZeroVector, FRotator::ZeroRotator);
	Core->AreaExtent = FVector2D(40000.f, 40000.f);
	// Only a built-on ground blockout keeps the streamer out.
	Core->BuildingMesh = Cube;
	Core->Regenerate();

	AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
	Streamer->PlayableArea = FBox2D(FVector2D(-600000.f), FVector2D(600000.f));
	Streamer->LoadRadius = 200000.f;
	Streamer->Buildings = { LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")) };
	World->BeginPlay();
	// A bare test world has no game mode to start actors; the streamer reads the blockout areas in BeginPlay.
	if (!Streamer->HasActorBegunPlay())
	{
		Streamer->DispatchBeginPlay();
	}

	const FBox2D Keepout(FVector2D(-40000.f), FVector2D(40000.f));
	const FBox2D Watch(FVector2D(-200000.f), FVector2D(200000.f));
	bool bInside = true, bOut = true;
	int32 FirstCount = 0, AgainCount = 0, AwayCount = 0;

	Streamer->UpdateAround(FVector::ZeroVector, 0.f, 0);
	const int32 NearTiles = Streamer->GetLoadedTileCount();
	const FVector First = InstanceSum(Streamer, Watch, FirstCount, bInside, bOut, Streamer->PlayableArea, Keepout);
	TestTrue(TEXT("tiles around the start were built"), NearTiles > 4 && FirstCount > 20);
	// Once play has begun a static component can't take a mesh after registering; every part must still have one.
	TestTrue(TEXT("streamer has begun play"), Streamer->HasActorBegunPlay());
	bool bAllMeshed = true;
	for (const UActorComponent* Comp : Streamer->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		bAllMeshed &= !Part || Part->GetStaticMesh() != nullptr;
	}
	TestTrue(TEXT("every building component has its mesh"), bAllMeshed);

	// Fly 5 km away: the start tiles unload; come back: they rebuild identically.
	Streamer->UpdateAround(FVector(500000.f, 0.f, 0.f), 0.f, 0);
	InstanceSum(Streamer, Watch, AwayCount, bInside, bOut, Streamer->PlayableArea, Keepout);
	TestEqual(TEXT("tiles left behind unload"), AwayCount, 0);
	Streamer->UpdateAround(FVector::ZeroVector, 0.f, 0);
	const FVector Again = InstanceSum(Streamer, Watch, AgainCount, bInside, bOut, Streamer->PlayableArea, Keepout);
	TestEqual(TEXT("revisited tiles get the same buildings"), AgainCount, FirstCount);
	TestTrue(TEXT("in the same places"), Again.Equals(First, 1.f));
	for (const UActorComponent* Comp : Streamer->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		TestTrue(TEXT("reused components keep a mesh"), !Part || Part->GetStaticMesh() != nullptr);
	}
	TestTrue(TEXT("never outside the playable area"), bInside);
	TestTrue(TEXT("never inside the hand-built blockout"), bOut);

	// Per-frame budget: one tile at a time.
	Streamer->UpdateAround(FVector(-500000.f, 0.f, 0.f), 0.f, 1);
	TestTrue(TEXT("budget limits tiles generated per update"), Streamer->GetLoadedTileCount() <= 1);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerOutskirtsTest, "KithCollateral.Streamer.Outskirts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerOutskirtsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("full city inside the core"), AKCCityStreamer::OutskirtsAlpha(50000.f, 100000.f, 400000.f), 0.f);
	TestEqual(TEXT("edge values past the outskirts"), AKCCityStreamer::OutskirtsAlpha(900000.f, 100000.f, 400000.f), 1.f);
	const float Mid = AKCCityStreamer::OutskirtsAlpha(250000.f, 100000.f, 400000.f);
	TestTrue(TEXT("fades in between"), Mid > 0.2f && Mid < 0.8f);

	// The outline is bent by noise: halfway out, some directions are still city and others already outskirts.
	const AKCCityStreamer* Defaults = GetDefault<AKCCityStreamer>();
	const float Halfway = (Defaults->CoreRadius + Defaults->OutskirtsRadius) * 0.5f;
	float Lowest = 1.f, Highest = 0.f, Out = 0.f, Chance = 0.f;
	for (int32 i = 0; i < 32; ++i)
	{
		const float Angle = UE_TWO_PI * i / 32.f;
		Defaults->EvaluateFalloff(Defaults->CityCenter + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Halfway, Out, Chance);
		Lowest = FMath::Min(Lowest, Out);
		Highest = FMath::Max(Highest, Out);
	}
	TestTrue(TEXT("the city's edge isn't a circle"), Highest - Lowest > 0.15f);
	Defaults->EvaluateFalloff(Defaults->CityCenter, Out, Chance);
	TestTrue(TEXT("every lot built at the centre"), Out == 0.f && Chance == 1.f);
	Defaults->EvaluateFalloff(Defaults->CityCenter + FVector2D(Defaults->OutskirtsRadius * 3.f, 0.f), Out, Chance);
	TestTrue(TEXT("sparse at the edge"), Out == 1.f && Chance <= Defaults->EdgeDensity * 2.f);

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	AStaticMeshActor* Ground = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -50.f), FRotator::ZeroRotator);
	Ground->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Ground->SetActorScale3D(FVector(30000.f, 30000.f, 1.f));

	AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
	Streamer->PlayableArea = FBox2D(FVector2D(-1200000.f), FVector2D(1200000.f));
	Streamer->LoadRadius = 120000.f;
	Streamer->CoreRadius = 100000.f;
	Streamer->OutskirtsRadius = 400000.f;
	Streamer->Buildings = { LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")) };
	World->BeginPlay();

	// Count and mean height of what's loaded around a point (everything else is unloaded by moving far first).
	auto Survey = [Streamer](const FVector& At, float& OutMeanHeight)
	{
		Streamer->UpdateAround(At, 0.f, 0);
		int32 Count = 0;
		double Heights = 0.0;
		for (const UActorComponent* Comp : Streamer->GetComponents())
		{
			const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
			for (int32 i = 0; Part && i < Part->GetInstanceCount(); ++i)
			{
				FTransform Xf;
				Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
				Heights += Part->GetStaticMesh()->GetBoundingBox().TransformBy(Xf).GetSize().Z;
				++Count;
			}
		}
		OutMeanHeight = Count > 0 ? static_cast<float>(Heights / Count) : 0.f;
		return Count;
	};
	float CoreHeight = 0.f, EdgeHeight = 0.f;
	const int32 CoreCount = Survey(FVector::ZeroVector, CoreHeight);
	const int32 EdgeCount = Survey(FVector(900000.f, 0.f, 0.f), EdgeHeight);
	TestTrue(TEXT("the core is built up"), CoreCount > 30);
	TestTrue(TEXT("far fewer buildings at the edge"), EdgeCount > 0 && EdgeCount < CoreCount / 3);
	AddInfo(FString::Printf(TEXT("core %d buildings, mean %.0f cm; edge %d, mean %.0f cm"), CoreCount, CoreHeight, EdgeCount, EdgeHeight));
	TestTrue(TEXT("edge buildings stay under the edge height"), EdgeHeight <= Streamer->EdgeMaxHeight + 1.f);
	// The test cylinder is as wide as it is tall, so even core buildings are squat; real pack towers contrast far more.
	TestTrue(TEXT("edge buildings are lower than the core's"), EdgeHeight < CoreHeight * 0.7f);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
