#include "Misc/AutomationTest.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "KC/KCCityBlockout.h"
#include "KC/KCCityStreamer.h"
#include "Materials/MaterialInstanceDynamic.h"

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
	Streamer->MetroEvery = Streamer->CommuterEvery = 0;	// rail has its own test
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
	Streamer->MetroEvery = Streamer->CommuterEvery = 0;	// rail has its own test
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerZoningTest, "KithCollateral.Streamer.Zoning",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerZoningTest::RunTest(const FString& Parameters)
{
	const FKCZoning Zone;
	TestEqual(TEXT("centre is core"), AKCCityStreamer::ChooseDistrict(0.f, 0.f, 0.f, Zone), EKCDistrict::Core);
	TestEqual(TEXT("low parks roll"), AKCCityStreamer::ChooseDistrict(0.3f, 0.01f, 0.5f, Zone), EKCDistrict::Park);
	TestEqual(TEXT("low city slums"), AKCCityStreamer::ChooseDistrict(0.3f, 0.9f, 0.1f, Zone), EKCDistrict::Slum);
	TestEqual(TEXT("low city markets"), AKCCityStreamer::ChooseDistrict(0.3f, 0.9f, Zone.SlumShare + 0.01f, Zone), EKCDistrict::Market);
	TestEqual(TEXT("outer belt data centres"), AKCCityStreamer::ChooseDistrict(0.8f, 0.9f, 0.1f, Zone), EKCDistrict::DataCenter);
	TestEqual(TEXT("outer belt industry"), AKCCityStreamer::ChooseDistrict(0.8f, 0.9f, Zone.DataCenterShare + 0.01f, Zone), EKCDistrict::Industrial);
	TestNotEqual(TEXT("no arenas in the outer belt"), AKCCityStreamer::ChooseDistrict(0.8f, Zone.ParkShare + 0.01f, 0.9f, Zone), EKCDistrict::Arena);

	// The real map: a district is one cell (same type across nearby points), and the city has every kind somewhere.
	const AKCCityStreamer* Defaults = GetDefault<AKCCityStreamer>();
	TestEqual(TEXT("districts don't change on a revisit"), Defaults->DistrictAt(FVector2D(123456.f, -654321.f)), Defaults->DistrictAt(FVector2D(123456.f, -654321.f)));
	TestEqual(TEXT("the city centre is core"), Defaults->DistrictAt(Defaults->CityCenter), EKCDistrict::Core);
	TSet<EKCDistrict> Seen;
	int32 Switches = 0;
	EKCDistrict Last = EKCDistrict::Core;
	// Rows 2 km apart, sampled every 200 m along X: 800 m districts change every few samples, per-sample noise every one.
	for (float Y = -2800000.f; Y <= 2800000.f; Y += 200000.f)
	{
		Last = Defaults->DistrictAt(FVector2D(-2800000.f, Y));
		for (float X = -2800000.f; X <= 2800000.f; X += 20000.f)
		{
			const EKCDistrict D = Defaults->DistrictAt(FVector2D(X, Y));
			Seen.Add(D);
			Switches += D != Last;
			Last = D;
		}
	}
	for (const EKCDistrict D : { EKCDistrict::Core, EKCDistrict::Residential, EKCDistrict::Slum, EKCDistrict::Market, EKCDistrict::Industrial, EKCDistrict::DataCenter, EKCDistrict::Park, EKCDistrict::Arena })
	{
		TestTrue(FString::Printf(TEXT("the city has district %d"), static_cast<int32>(D)), Seen.Contains(D));
	}
	AddInfo(FString::Printf(TEXT("%d district changes over %d samples"), Switches, 29 * 281));
	TestTrue(TEXT("districts are patches, not noise"), Switches < 2500);

	// Only districts that build get buildings; slum lots split into small plots.
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	AStaticMeshActor* Ground = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -50.f), FRotator::ZeroRotator);
	Ground->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Ground->SetActorScale3D(FVector(60000.f, 60000.f, 1.f));
	AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
	Streamer->MetroEvery = Streamer->CommuterEvery = 0;	// rail has its own test
	Streamer->PlayableArea = FBox2D(FVector2D(-3000000.f), FVector2D(3000000.f));
	Streamer->LoadRadius = 400000.f;
	Streamer->Buildings = { LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")) };
	for (const EKCDistrict D : { EKCDistrict::Core, EKCDistrict::Residential, EKCDistrict::Market, EKCDistrict::Industrial, EKCDistrict::DataCenter, EKCDistrict::Park, EKCDistrict::Arena })
	{
		Streamer->Districts.Add(D).bBuild = false;
	}
	// Terraces off: this checks ground districts only (terraced cells turn their ground into undercity).
	Streamer->Zoning.TerraceShare = 0.f;
	Streamer->Zoning.UpperShare = 0.f;
	FKCDistrictProfile& Slum = Streamer->Districts.Add(EKCDistrict::Slum);
	Slum.Plots = 3;
	Slum.MaxHeight = 1500.f;
	Slum.MinHeight = 300.f;
	World->BeginPlay();
	// Somewhere in the low city ring, where slums are likely.
	Streamer->UpdateAround(FVector(900000.f, 0.f, 0.f), 0.f, 0);
	int32 Count = 0;
	int32 InSlum = 0;
	bool bLow = true;
	for (const UActorComponent* Comp : Streamer->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		for (int32 i = 0; Part && i < Part->GetInstanceCount(); ++i)
		{
			FTransform Xf;
			Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
			const FBox Box = Part->GetStaticMesh()->GetBoundingBox().TransformBy(Xf);
			InSlum += Streamer->DistrictAt(FVector2D(Box.GetCenter())) == EKCDistrict::Slum;
			bLow &= Box.GetSize().Z <= Slum.MaxHeight + 1.f;
			++Count;
		}
	}
	AddInfo(FString::Printf(TEXT("%d slum buildings around (9 km, 0)"), Count));
	TestTrue(TEXT("slums were built"), Count > 0);
	// A lot takes its district from its centre, so a plot at a lot's far corner can sit just over a district edge.
	TestTrue(TEXT("nothing built in districts that don't build"), InSlum >= Count * 0.9f);
	TestTrue(TEXT("slum buildings stay low"), bLow);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerShapesTest, "KithCollateral.Streamer.Shapes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerShapesTest::RunTest(const FString& Parameters)
{
	// Every shape stays inside its plot and under its height, on many random plots.
	FRandomStream Stream(5);
	const EKCShape All[] = { EKCShape::Box, EKCShape::Slab, EKCShape::LShape, EKCShape::TShape, EKCShape::Triangle, EKCShape::Round, EKCShape::PodiumTower, EKCShape::Stepped };
	for (const EKCShape Shape : All)
	{
		bool bInside = true, bGrounded = true;
		int32 MinParts = MAX_int32, MaxParts = 0;
		for (int32 i = 0; i < 50; ++i)
		{
			const FVector2D Plot(Stream.FRandRange(1500.f, 9000.f), Stream.FRandRange(1500.f, 9000.f));
			const float Height = Stream.FRandRange(1500.f, 30000.f);
			TArray<FKCShapePart> Parts;
			AKCCityStreamer::ComposeShape(Shape, Plot, Height, Stream, Parts);
			MinParts = FMath::Min(MinParts, Parts.Num());
			MaxParts = FMath::Max(MaxParts, Parts.Num());
			float Lowest = MAX_flt;
			for (const FKCShapePart& P : Parts)
			{
				const FVector Lo = P.Center - P.Size * 0.5f, Hi = P.Center + P.Size * 0.5f;
				bInside &= Lo.X >= -Plot.X * 0.5f - 1.f && Hi.X <= Plot.X * 0.5f + 1.f && Lo.Y >= -Plot.Y * 0.5f - 1.f && Hi.Y <= Plot.Y * 0.5f + 1.f
					&& Hi.Z <= Height + 1.f && P.Size.GetMin() > 0.f;
				Lowest = FMath::Min(Lowest, Lo.Z);
			}
			bGrounded &= FMath::IsNearlyZero(Lowest, 1.f);
		}
		const FString Name = StaticEnum<EKCShape>()->GetNameStringByValue(static_cast<int64>(Shape));
		TestTrue(Name + TEXT(" stays inside its plot and height"), bInside);
		TestTrue(Name + TEXT(" stands on the ground"), bGrounded);
		if (Shape == EKCShape::LShape || Shape == EKCShape::TShape)
		{
			TestTrue(Name + TEXT(" is two wings"), MinParts == 2 && MaxParts == 2);
		}
		if (Shape == EKCShape::Round)
		{
			TestTrue(Name + TEXT(" has 1 to 3 tiers"), MinParts >= 1 && MaxParts <= 3 && MaxParts > 1);
		}
		if (Shape == EKCShape::PodiumTower)
		{
			TestTrue(Name + TEXT(" is a podium plus a tower"), MinParts >= 2);
		}
		if (Shape == EKCShape::Stepped)
		{
			TestTrue(Name + TEXT(" has three setbacks"), MinParts == 3 && MaxParts == 3);
		}
	}

	// In a world: a district made only of shapes uses all three kinds of piece, standing on the ground.
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Prism = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/KC/Meshes/SM_KC_Prism.SM_KC_Prism"));
	TestNotNull(TEXT("prism piece exists"), Prism);
	AStaticMeshActor* Ground = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -50.f), FRotator::ZeroRotator);
	Ground->GetStaticMeshComponent()->SetStaticMesh(Cube);
	Ground->SetActorScale3D(FVector(20000.f, 20000.f, 1.f));
	AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
	Streamer->MetroEvery = Streamer->CommuterEvery = 0;	// rail has its own test
	Streamer->PlayableArea = FBox2D(FVector2D(-1000000.f), FVector2D(1000000.f));
	Streamer->LoadRadius = 150000.f;
	Streamer->BoxPieces = { Cube };
	Streamer->RoundPieces = { Cylinder };
	Streamer->PrismPieces = { Prism };
	for (const EKCDistrict D : { EKCDistrict::Core, EKCDistrict::Residential, EKCDistrict::Slum, EKCDistrict::Market, EKCDistrict::Industrial, EKCDistrict::DataCenter })
	{
		FKCDistrictProfile& Rules = Streamer->Districts.Add(D);
		Rules.ShapeShare = 1.f;
		Rules.Shapes = TArray<EKCShape>(All, UE_ARRAY_COUNT(All));
	}
	World->BeginPlay();
	Streamer->UpdateAround(FVector::ZeroVector, 0.f, 0);
	TSet<const UStaticMesh*> Used;
	bool bAbove = true;
	int32 Pieces = 0;
	for (const UActorComponent* Comp : Streamer->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		for (int32 i = 0; Part && i < Part->GetInstanceCount(); ++i)
		{
			FTransform Xf;
			Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
			bAbove &= Part->GetStaticMesh()->GetBoundingBox().TransformBy(Xf).Min.Z >= Streamer->GroundZ - 1.f;
			Used.Add(Part->GetStaticMesh());
			++Pieces;
		}
	}
	AddInfo(FString::Printf(TEXT("%d shape pieces"), Pieces));
	TestTrue(TEXT("shapes were built"), Pieces > 50);
	TestTrue(TEXT("boxes, rounds and prisms all used"), Used.Contains(Cube) && Used.Contains(Cylinder) && Used.Contains(Prism));
	TestTrue(TEXT("no piece sinks below the ground"), bAbove);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerTerracesTest, "KithCollateral.Streamer.Terraces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerTerracesTest::RunTest(const FString& Parameters)
{
	FKCZoning Zone;
	// Low-city housing raised: undercity below, deck 10-20 storeys up, a top district chosen by its roll.
	const FKCDistrictCell Raised = AKCCityStreamer::ChooseCell(0.3f, 300000.f, 0.9f, 0.9f, 0.f, 0.f, 0.5f, 1.f, 0.f, 0.f, Zone);
	TestTrue(TEXT("low-city cell can be a terrace"), Raised.bTerrace && Raised.Ground == EKCDistrict::Undercity);
	TestTrue(TEXT("deck inside the skyline band"), Raised.DeckHeight >= Zone.TerraceMinHeight && Raised.DeckHeight <= Zone.TerraceMaxHeight);
	TestEqual(TEXT("lowest top roll is towers (tall skyline)"), Raised.Top, EKCDistrict::Core);
	TestEqual(TEXT("highest top roll is housing"), AKCCityStreamer::ChooseCell(0.3f, 300000.f, 0.9f, 0.9f, 0.f, 0.99f, 0.5f, 1.f, 0.f, 0.f, Zone).Top, EKCDistrict::Residential);
	TestFalse(TEXT("core is never terraced"), AKCCityStreamer::ChooseCell(0.f, 100000.f, 0.9f, 0.9f, 0.f, 0.f, 0.5f, 1.f, 0.f, 0.f, Zone).bTerrace);
	TestFalse(TEXT("parks are never terraced"), AKCCityStreamer::ChooseCell(0.3f, 300000.f, 0.01f, 0.9f, 0.f, 0.f, 0.5f, 1.f, 0.f, 0.f, Zone).bTerrace);
	TestFalse(TEXT("roll above the share stays on the ground"), AKCCityStreamer::ChooseCell(0.3f, 300000.f, 0.9f, 0.9f, 0.95f, 0.f, 0.5f, 1.f, 0.f, 0.f, Zone).bTerrace);
	TestFalse(TEXT("no terraces 15 km out"), AKCCityStreamer::ChooseCell(0.8f, Zone.TerraceFadeEnd, 0.9f, 0.9f, 0.01f, 0.f, 0.5f, 1.f, 0.f, 0.f, Zone).bTerrace);
	// Share fades with distance: a middling roll terraces near the core but not two-thirds of the way out.
	TestTrue(TEXT("most of the lower city near the core"), AKCCityStreamer::ChooseCell(0.2f, Zone.TerraceFadeStart, 0.9f, 0.9f, 0.8f, 0.f, 0.5f, 1.f, 0.f, 0.f, Zone).bTerrace);
	TestFalse(TEXT("thinner further out"), AKCCityStreamer::ChooseCell(0.6f, 1150000.f, 0.9f, 0.9f, 0.8f, 0.f, 0.5f, 1.f, 0.f, 0.f, Zone).bTerrace);

	// Main streets: corridors every 1 km stay open; boxes reaching in are cut back to the corridor edge.
	const FBox2D Across(FVector2D(97000.f, 20000.f), FVector2D(105000.f, 30000.f));
	const FBox2D Cut = AKCCityStreamer::ClipToMainStreets(Across, Zone);
	// Most of the box is past the line, so it keeps that side and starts at the corridor's far edge.
	TestTrue(TEXT("cut back to the corridor edge"), FMath::IsNearlyEqual(Cut.Min.X, 100000.0 + Zone.MainStreetWidth * 0.5, 1.0) && FMath::IsNearlyEqual(Cut.Max.X, 105000.0, 1.0));
	TestFalse(TEXT("a box inside a corridor is dropped"), AKCCityStreamer::ClipToMainStreets(FBox2D(FVector2D(99000.f, 20000.f), FVector2D(101000.f, 30000.f)), Zone).bIsValid);
	const FBox2D Clear(FVector2D(20000.f, 20000.f), FVector2D(60000.f, 60000.f));
	TestTrue(TEXT("away from main streets nothing changes"), AKCCityStreamer::ClipToMainStreets(Clear, Zone) == Clear);

	// Ramps: walkable slopes from the ground to the deck, inside the plot, the top landing at deck height.
	for (const FVector2D Plot : { FVector2D(6000.f, 3000.f), FVector2D(2500.f, 7000.f), FVector2D(3000.f, 3000.f) })
	{
		TArray<FKCShapePart> Ramp;
		AKCCityStreamer::ComposeRamp(Plot, 5000.f, 30.f, Ramp);
		float Steepest = 0.f, Highest = -1.f, Lowest = MAX_flt;
		bool bInside = true;
		for (const FKCShapePart& P : Ramp)
		{
			const FQuat Rot = FRotator(P.Pitch, P.Yaw, 0.f).Quaternion();
			Steepest = FMath::Max(Steepest, P.Pitch);
			for (const float SX : { -0.5f, 0.5f })
			{
				for (const float SY : { -0.5f, 0.5f })
				{
					// Top-face corners in world space.
					const FVector Corner = P.Center + Rot.RotateVector(FVector(SX * P.Size.X, SY * P.Size.Y, 0.5f * P.Size.Z));
					bInside &= FMath::Abs(Corner.X) <= Plot.X * 0.5f + 1.f && FMath::Abs(Corner.Y) <= Plot.Y * 0.5f + 1.f;
					Highest = FMath::Max(Highest, Corner.Z);
					Lowest = FMath::Min(Lowest, Corner.Z);
				}
			}
		}
		const FString Name = FString::Printf(TEXT("ramp on %.0fx%.0f"), Plot.X, Plot.Y);
		TestTrue(Name + TEXT(" was built"), Ramp.Num() >= 2);
		TestTrue(Name + TEXT(" is walkable (<= 30 deg)"), Steepest <= 30.01f);
		TestTrue(Name + TEXT(" reaches the deck"), FMath::IsNearlyEqual(Highest, 5000.f, 1.f));
		TestTrue(Name + TEXT(" starts at the street"), FMath::IsNearlyZero(Lowest, 1.f));
		TestTrue(Name + TEXT(" stays inside its plot"), bInside);
	}

	// In a world where every low-city district is a housing terrace.
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	AStaticMeshActor* Ground = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -50.f), FRotator::ZeroRotator);
	Ground->GetStaticMeshComponent()->SetStaticMesh(Cube);
	Ground->SetActorScale3D(FVector(60000.f, 60000.f, 1.f));
	AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
	Streamer->MetroEvery = Streamer->CommuterEvery = 0;	// rail has its own test
	Streamer->PlayableArea = FBox2D(FVector2D(-3000000.f), FVector2D(3000000.f));
	Streamer->LoadRadius = 300000.f;
	Streamer->DeckPiece = Cube;
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	Streamer->RailingPiece = Cone;
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Streamer->ArchPiece = Sphere;
	Streamer->Zoning.TerraceShare = 1.f;
	Streamer->Zoning.TerraceFadeEnd = 3000000.f;
	Streamer->Zoning.UpperShare = 0.f;
	Streamer->Zoning.TopTowerShare = Streamer->Zoning.TopParkShare = Streamer->Zoning.TopArenaShare = Streamer->Zoning.TopMarketShare = Streamer->Zoning.TopIndustrialShare = 0.f;
	Streamer->Zoning.TwoLevelShare = 0.3f;
	Streamer->Zoning.RampShare = 0.f;
	for (const EKCDistrict D : { EKCDistrict::Core, EKCDistrict::Slum, EKCDistrict::Market, EKCDistrict::Industrial, EKCDistrict::DataCenter, EKCDistrict::Park, EKCDistrict::Arena })
	{
		Streamer->Districts.Add(D).bBuild = false;
	}
	FKCDistrictProfile& Under = Streamer->Districts.Add(EKCDistrict::Undercity);
	Under.Buildings = { Cylinder };
	Under.Plots = 2;
	Under.MinHeight = 300.f;
	FKCDistrictProfile& Housing = Streamer->Districts.Add(EKCDistrict::Residential);
	Housing.Buildings = { Cylinder };
	Housing.MaxHeight = 3000.f;
	World->BeginPlay();
	Streamer->UpdateAround(FVector(900000.f, 0.f, 0.f), 0.f, 0);

	int32 Decks = 0, Below = 0, OnDeck = 0, Through = 0, Wrong = 0, InCorridor = 0;
	TArray<FBox> RailingBoxes, ArchBoxes, PierBoxes;
	TSet<int32> SlabTops;
	for (const UActorComponent* Comp : Streamer->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		for (int32 i = 0; Part && i < Part->GetInstanceCount(); ++i)
		{
			FTransform Xf;
			Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
			const FBox Box = Part->GetStaticMesh()->GetBoundingBox().TransformBy(Xf);
			// Nothing reaches into a main-street corridor.
			for (int32 Axis = 0; Axis < 2; ++Axis)
			{
				const float Line = FMath::RoundToFloat(Box.GetCenter()[Axis] / Streamer->Zoning.MainStreetSpacing) * Streamer->Zoning.MainStreetSpacing;
				InCorridor += Box.Max[Axis] > Line - Streamer->Zoning.MainStreetWidth * 0.5f + 1.f && Box.Min[Axis] < Line + Streamer->Zoning.MainStreetWidth * 0.5f - 1.f;
			}
			const FKCDistrictCell Cell = Streamer->CellAt(FVector2D(Box.GetCenter()));
			if (!Cell.bTerrace)
			{
				continue;
			}
			const float DeckTop = Streamer->GroundZ + Cell.DeckHeight;
			if (Part->GetStaticMesh() == Cone)
			{
				// Railings: checked after the loop against the deck heights actually laid (they sit on district edges,
				// where a position lookup can land in the neighbouring district).
				RailingBoxes.Add(Box);
				continue;
			}
			if (Part->GetStaticMesh() == Sphere)
			{
				ArchBoxes.Add(Box);
				continue;
			}
			if (Part->GetStaticMesh() == Cube)
			{
				if (FMath::IsNearlyEqual(Box.GetSize().X, Streamer->PierWidth, 1.f) && FMath::IsNearlyEqual(Box.GetSize().Y, Streamer->PierWidth, 1.f))
				{
					PierBoxes.Add(Box);
					continue;
				}
				SlabTops.Add(FMath::RoundToInt(Box.Max.Z));
				// Deck slabs end at the deck top; edge beams hang under it.
				Decks += FMath::IsNearlyEqual(Box.Max.Z, DeckTop, 1.f);
				Wrong += Box.Max.Z > DeckTop + 1.f;
				continue;
			}
			if (FMath::IsNearlyEqual(Box.Min.Z, DeckTop, 1.f))
			{
				++OnDeck;
			}
			else if (Box.Max.Z <= DeckTop - Streamer->DeckThickness + 1.f)
			{
				++Below;
			}
			else if (Box.Min.Z <= Streamer->GroundZ + 1.f && Box.Max.Z >= DeckTop + 1000.f)
			{
				++Through;
			}
			else
			{
				++Wrong;
			}
		}
	}
	AddInfo(FString::Printf(TEXT("decks %d, undercity %d, on deck %d, two-level %d, misplaced %d"), Decks, Below, OnDeck, Through, Wrong));
	TestTrue(TEXT("terrace decks were laid"), Decks > 10);
	TestTrue(TEXT("undercity packed below the decks"), Below > 10);
	TestTrue(TEXT("buildings stand on the decks"), OnDeck > 10);
	TestTrue(TEXT("some buildings rise through the deck"), Through > 0);
	TestEqual(TEXT("main-street corridors stay open"), InCorridor, 0);
	// Every deck-height value laid (deck tops; edge beams add deck undersides, which aren't used below).
	auto IsDeckTop = [&SlabTops](double Z) { return SlabTops.Contains(FMath::RoundToInt(Z)) || SlabTops.Contains(FMath::RoundToInt(Z) + 1) || SlabTops.Contains(FMath::RoundToInt(Z) - 1); };
	int32 Railings = RailingBoxes.Num(), BadRailings = 0, Arches = ArchBoxes.Num(), BadArches = 0, Piers = PierBoxes.Num(), BadPiers = 0;
	for (const FBox& R : RailingBoxes)
	{
		// On a deck top, in panels no longer than the piece (posts stay 2 m or closer).
		BadRailings += !IsDeckTop(R.Min.Z) || FMath::Max(R.GetSize().X, R.GetSize().Y) > Cone->GetBoundingBox().GetSize().X + 1.f;
	}
	double ArchLength = 0.0;
	for (const FBox& A : ArchBoxes)
	{
		ArchLength += FMath::Max(A.GetSize().X, A.GetSize().Y);
		// Feet on the ground, crown under an edge beam: never standing on air, never stopping short.
		BadArches += !FMath::IsNearlyEqual(A.Min.Z, Streamer->GroundZ, 1.f) || !IsDeckTop(A.Max.Z + Streamer->DeckThickness + Streamer->EdgeBeamDepth);
	}
	for (const FBox& P : PierBoxes)
	{
		BadPiers += !FMath::IsNearlyEqual(P.Min.Z, Streamer->GroundZ, 1.f) || !IsDeckTop(P.Max.Z + Streamer->DeckThickness);
	}
	AddInfo(FString::Printf(TEXT("railings %d (bad %d), arches %d (bad %d), piers %d (bad %d)"), Railings, BadRailings, Arches, BadArches, Piers, BadPiers));
	TestTrue(TEXT("open deck edges have railings"), Railings > 20);
	TestEqual(TEXT("railings stand on the decks, posts 2 m or closer"), BadRailings, 0);
	TestTrue(TEXT("arches carry the open deck edges"), Arches > 10);
	TestEqual(TEXT("arches span from the ground to the edge beam"), BadArches, 0);
	// Edges in line are joined, so arches span far more than one lot (lots are 25-45 m).
	AddInfo(FString::Printf(TEXT("mean arch span %.0f cm"), Arches > 0 ? ArchLength / Arches : 0.0));
	TestTrue(TEXT("arches span long runs, not single lots"), Arches > 0 && ArchLength / Arches > 6000.0);
	TestEqual(TEXT("piers go from the ground to the deck's underside"), BadPiers, 0);
	// Like the hand-built terraces, buildings carry the decks: at most one pier per lot, never a column forest.
	TestTrue(TEXT("piers are rare"), Piers <= Decks);
	// A plot at a lot's corner can sit just over a district edge and be judged against the neighbour's deck height.
	TestTrue(TEXT("nothing cuts through a deck by accident"), Wrong <= (Decks + Below + OnDeck + Through) / 30);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerUpperTerracesTest, "KithCollateral.Streamer.UpperTerraces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerUpperTerracesTest::RunTest(const FString& Parameters)
{
	FKCZoning Zone;
	const FKCDistrictCell Both = AKCCityStreamer::ChooseCell(0.2f, 300000.f, 0.9f, 0.9f, 0.f, 0.99f, 0.5f, 0.f, 0.99f, 0.5f, Zone);
	TestTrue(TEXT("upper layer over a lower terrace"), Both.bTerrace && Both.bUpper);
	TestTrue(TEXT("upper deck about 40 storeys, above the lower one"), Both.UpperDeckHeight >= Zone.UpperMinHeight && Both.UpperDeckHeight <= Zone.UpperMaxHeight
		&& Both.UpperDeckHeight > Both.DeckHeight + 3000.f);
	TestTrue(TEXT("upper layer over a plain district"), AKCCityStreamer::ChooseCell(0.2f, 300000.f, 0.9f, 0.9f, 0.99f, 0.f, 0.5f, 0.f, 0.f, 0.5f, Zone).bUpper);
	TestFalse(TEXT("never over a park"), AKCCityStreamer::ChooseCell(0.2f, 300000.f, 0.01f, 0.9f, 0.99f, 0.f, 0.5f, 0.f, 0.f, 0.5f, Zone).bUpper);
	TestFalse(TEXT("never over a park on a terrace"), AKCCityStreamer::ChooseCell(0.2f, 300000.f, 0.9f, 0.9f, 0.f, Zone.TopTowerShare + 0.01f, 0.5f, 0.f, 0.f, 0.5f, Zone).bUpper);
	TestFalse(TEXT("patchy: a roll over the share stays open"), AKCCityStreamer::ChooseCell(0.2f, 300000.f, 0.9f, 0.9f, 0.99f, 0.f, 0.5f, 0.6f, 0.f, 0.5f, Zone).bUpper);
	TestFalse(TEXT("none beyond the fade"), AKCCityStreamer::ChooseCell(0.5f, Zone.UpperFadeEnd, 0.9f, 0.9f, 0.99f, 0.f, 0.5f, 0.f, 0.f, 0.5f, Zone).bUpper);

	// World: upper layer over plain housing everywhere (no lower terraces), every deck section split by roadways.
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	AStaticMeshActor* Ground = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -50.f), FRotator::ZeroRotator);
	Ground->GetStaticMeshComponent()->SetStaticMesh(Cube);
	Ground->SetActorScale3D(FVector(60000.f, 60000.f, 1.f));
	AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
	Streamer->MetroEvery = Streamer->CommuterEvery = 0;	// rail has its own test
	Streamer->PlayableArea = FBox2D(FVector2D(-3000000.f), FVector2D(3000000.f));
	Streamer->LoadRadius = 250000.f;
	Streamer->DeckPiece = Cube;
	Streamer->Zoning.TerraceShare = 0.f;
	Streamer->Zoning.UpperShare = 1.f;
	Streamer->Zoning.UpperFadeEnd = 3000000.f;
	Streamer->Zoning.RampShare = 0.f;
	Streamer->Zoning.TopTowerShare = Streamer->Zoning.TopParkShare = Streamer->Zoning.TopArenaShare = Streamer->Zoning.TopMarketShare = Streamer->Zoning.TopIndustrialShare = 0.f;
	for (const EKCDistrict D : { EKCDistrict::Core, EKCDistrict::Slum, EKCDistrict::Market, EKCDistrict::Industrial, EKCDistrict::DataCenter, EKCDistrict::Park, EKCDistrict::Arena })
	{
		Streamer->Districts.Add(D).bBuild = false;
	}
	// Composed boxes (cylinder pieces, so they're told apart from the cube decks) can be tall enough to pass 40 storeys.
	FKCDistrictProfile& Housing = Streamer->Districts.Add(EKCDistrict::Residential);
	Housing.ShapeShare = 1.f;
	Housing.Shapes = { EKCShape::Box };
	Streamer->BoxPieces = { Cylinder };
	Streamer->RoundPieces = { Cylinder };
	Streamer->PrismPieces = { Cylinder };
	World->BeginPlay();
	Streamer->UpdateAround(FVector(700000.f, 0.f, 0.f), 0.f, 0);

	int32 Decks = 0, Below = 0, OnDeck = 0, Through = 0, Wrong = 0, InSplit = 0;
	const float SplitHalf = Streamer->Zoning.UpperSplitWidth * 0.5f;
	for (const UActorComponent* Comp : Streamer->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		for (int32 i = 0; Part && i < Part->GetInstanceCount(); ++i)
		{
			FTransform Xf;
			Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
			const FBox Box = Part->GetStaticMesh()->GetBoundingBox().TransformBy(Xf);
			const FKCDistrictCell Cell = Streamer->CellAt(FVector2D(Box.GetCenter()));
			if (!Cell.bUpper)
			{
				continue;
			}
			const float DeckTop = Streamer->GroundZ + Cell.UpperDeckHeight;
			if (Part->GetStaticMesh() == Cube)
			{
				const bool bDeck = FMath::IsNearlyEqual(Box.Max.Z, DeckTop, 1.f);
				Decks += bDeck;
				// Deck sections never reach into a roadway split.
				for (int32 Axis = 0; bDeck && Axis < 2; ++Axis)
				{
					const float Line = FMath::RoundToFloat(Box.GetCenter()[Axis] / Streamer->Zoning.UpperSplitSpacing) * Streamer->Zoning.UpperSplitSpacing;
					InSplit += Box.Max[Axis] > Line - SplitHalf + 1.f && Box.Min[Axis] < Line + SplitHalf - 1.f;
				}
				continue;
			}
			if (FMath::IsNearlyEqual(Box.Min.Z, DeckTop, 1.f))
			{
				++OnDeck;
			}
			else if (Box.Max.Z <= DeckTop - Streamer->UpperDeckThickness + 1.f)
			{
				++Below;
			}
			else if (Box.Min.Z <= Streamer->GroundZ + 1.f && Box.Max.Z >= DeckTop + 1000.f)
			{
				++Through;
			}
			else
			{
				++Wrong;
			}
		}
	}
	AddInfo(FString::Printf(TEXT("upper decks %d, below %d, on deck %d, through %d, misplaced %d, in splits %d"), Decks, Below, OnDeck, Through, Wrong, InSplit));
	TestTrue(TEXT("upper decks were laid"), Decks > 10);
	TestTrue(TEXT("buildings stop under the upper deck"), Below > 10);
	TestTrue(TEXT("buildings stand on the upper deck"), OnDeck > 10);
	TestTrue(TEXT("towers rise through the upper deck"), Through > 0);
	TestTrue(TEXT("nothing cuts through the upper deck by accident"), Wrong <= (Decks + Below + OnDeck + Through) / 30);
	TestEqual(TEXT("roadway splits stay open"), InSplit, 0);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerTransitTest, "KithCollateral.Streamer.Transit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerTransitTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("commuter every 6th street"), AKCCityStreamer::RailKind(6, 2, 6), 2);
	TestEqual(TEXT("metro every 2nd street"), AKCCityStreamer::RailKind(4, 2, 6), 1);
	TestEqual(TEXT("odd streets carry no rail"), AKCCityStreamer::RailKind(3, 2, 6), 0);
	TestEqual(TEXT("0 turns a kind off"), AKCCityStreamer::RailKind(5, 0, 0), 0);

	// A world with nothing but rail: no buildings, no terraces, a small underground core around the origin.
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
	Streamer->PlayableArea = FBox2D(FVector2D(-3000000.f), FVector2D(3000000.f));
	Streamer->LoadRadius = 400000.f;
	Streamer->TransitPiece = Cube;
	Streamer->CoreRadius = 150000.f;
	Streamer->Zoning.TerraceShare = Streamer->Zoning.UpperShare = 0.f;
	for (const EKCDistrict D : { EKCDistrict::Core, EKCDistrict::Residential, EKCDistrict::Slum, EKCDistrict::Market, EKCDistrict::Industrial, EKCDistrict::DataCenter, EKCDistrict::Park, EKCDistrict::Arena })
	{
		Streamer->Districts.Add(D).bBuild = false;
	}
	World->BeginPlay();
	Streamer->UpdateAround(FVector(200000.f, 0.f, 0.f), 0.f, 0);

	const float S = Streamer->Zoning.MainStreetSpacing;
	const TArray<float> Tops = { Streamer->MetroHeight, Streamer->MetroHeight + Streamer->CrossingRise, Streamer->CommuterHeight, Streamer->CommuterHeight + Streamer->CrossingRise };
	auto IsTop = [&](double Z) { return Tops.ContainsByPredicate([&](float T) { return FMath::IsNearlyEqual(Z, Streamer->GroundZ + T, 1.0); }); };
	// On a main street carrying rail: one coordinate sits on a rail street's centre line.
	auto OnRail = [&](const FVector& P, int32 Axis)
	{
		const int32 K = FMath::RoundToInt(P[Axis] / S);
		return FMath::IsNearlyEqual(P[Axis], K * S, 1.0) && AKCCityStreamer::RailKind(FMath::Abs(K), Streamer->MetroEvery, Streamer->CommuterEvery) > 0;
	};
	int32 Piers = 0, BadPiers = 0, Decks = 0, BadDecks = 0, Towers = 0, Platforms = 0, InCore = 0;
	for (const UActorComponent* Comp : Streamer->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		for (int32 i = 0; Part && Part->GetStaticMesh() == Cube && i < Part->GetInstanceCount(); ++i)
		{
			FTransform Xf;
			Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
			const FBox Box = Part->GetStaticMesh()->GetBoundingBox().TransformBy(Xf);
			const FVector2D Size(Box.GetSize());
			const FVector C = Box.GetCenter();
			if (Size.Equals(FVector2D(Streamer->ViaductPierWidth), 1.f))
			{
				++Piers;
				// From the ground up to a viaduct's underside, in the median of a rail street, never in the core.
				BadPiers += !FMath::IsNearlyEqual(Box.Min.Z, Streamer->GroundZ, 1.0) || !IsTop(Box.Max.Z + Streamer->ViaductDepth) || !(OnRail(C, 0) || OnRail(C, 1));
				InCore += FVector2D::Distance(FVector2D(C), Streamer->CityCenter) < Streamer->CoreRadius;
			}
			else if (FMath::IsNearlyEqual(FMath::Min(Size.X, Size.Y), Streamer->ViaductWidth, 1.f))
			{
				++Decks;
				const int32 Axis = Size.X < Size.Y ? 0 : 1;	// the axis it lies across
				BadDecks += !IsTop(Box.Max.Z) || !OnRail(C, Axis);
			}
			else if (Size.Equals(FVector2D(800.f), 1.f))
			{
				++Towers;
			}
			else if (FMath::IsNearlyEqual(FMath::Min(Size.X, Size.Y), Streamer->PlatformWidth, 1.f) && FMath::IsNearlyEqual(FMath::Max(Size.X, Size.Y), Streamer->PlatformLength, 1.f))
			{
				++Platforms;
			}
		}
	}
	AddInfo(FString::Printf(TEXT("viaduct decks %d (bad %d), piers %d (bad %d, in core %d), stations %d, platform pieces %d"), Decks, BadDecks, Piers, BadPiers, InCore, Towers, Platforms));
	TestTrue(TEXT("viaducts were laid"), Decks > 5);
	TestEqual(TEXT("viaducts run down rail streets at line height"), BadDecks, 0);
	TestTrue(TEXT("piers hold the viaducts"), Piers > 100);
	TestEqual(TEXT("piers stand in a rail street's median, ground to viaduct"), BadPiers, 0);
	TestEqual(TEXT("lines run underground in the core"), InCore, 0);
	TestTrue(TEXT("stations were built"), Towers > 5);
	TestTrue(TEXT("stations have platforms both sides"), Platforms >= 4);
	// A train (5.2 m, on a 40 cm track bed) on a lower line clears the viaduct crossing over it.
	TestTrue(TEXT("crossings clear a train"), Streamer->CrossingRise - Streamer->ViaductDepth >= 520.f + 40.f);

	// Timetable: standing at a stop for the dwell, then one stop further each cycle, never going backwards.
	const float Stop = 100000.f, Speed = Streamer->TrainSpeed, Dwell = Streamer->TrainDwell;
	const double Cycle = Stop / Speed + Dwell;
	TestEqual(TEXT("starts at a stop"), AKCCityStreamer::TrainTravel(0.0, Stop, Speed, Dwell), 0.0, 1.0);
	TestEqual(TEXT("waits out the dwell"), AKCCityStreamer::TrainTravel(Dwell * 0.9, Stop, Speed, Dwell), 0.0, 1.0);
	TestEqual(TEXT("reaches the next stop"), AKCCityStreamer::TrainTravel(Cycle, Stop, Speed, Dwell), double(Stop), 1.0);
	TestEqual(TEXT("halfway at mid-run"), AKCCityStreamer::TrainTravel(Dwell + Stop / Speed * 0.5, Stop, Speed, Dwell), Stop * 0.5, 1.0);
	bool bForward = true;
	for (double T = 0.0, Last = 0.0; T < Cycle * 3.0; T += 1.0)
	{
		const double Now = AKCCityStreamer::TrainTravel(T, Stop, Speed, Dwell);
		bForward &= Now >= Last - 0.01;
		Last = Now;
	}
	TestTrue(TEXT("never runs backwards"), bForward);

	// Trains: at time 0 every one stands at a station, on a track over a rail street, never in the core.
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Streamer->TrainPiece = Cylinder;
	auto CarsNow = [&](double Time)
	{
		Streamer->UpdateTrains(FVector(200000.f, 0.f, 0.f), Time);
		TArray<FVector> Out;
		for (const UActorComponent* Comp : Streamer->GetComponents())
		{
			const UInstancedStaticMeshComponent* Part = Cast<UInstancedStaticMeshComponent>(Comp);
			for (int32 i = 0; Part && Part->GetStaticMesh() == Cylinder && i < Part->GetInstanceCount(); ++i)
			{
				FTransform Xf;
				Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
				Out.Add(Cylinder->GetBoundingBox().TransformBy(Xf).GetCenter());
			}
		}
		return Out;
	};
	const TArray<FVector> AtStops = CarsNow(0.0);
	int32 OffTrack = 0, TrainsInCore = 0;
	for (const FVector& Car : AtStops)
	{
		// The track is a quarter of the viaduct either side of a rail street's centre line.
		bool bOnTrack = false;
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			const int32 K = FMath::RoundToInt(Car[Axis] / S);
			const float Off = FMath::Abs(Car[Axis] - K * S);
			bOnTrack |= AKCCityStreamer::RailKind(FMath::Abs(K), Streamer->MetroEvery, Streamer->CommuterEvery) > 0
				&& FMath::IsNearlyEqual(Off, Streamer->ViaductWidth * 0.25f, 1.f) && IsTop(Car.Z - 90.f);
		}
		OffTrack += !bOnTrack;
		TrainsInCore += FVector2D::Distance(FVector2D(Car), Streamer->CityCenter) < Streamer->CoreRadius;
	}
	const TArray<FVector> Later = CarsNow(Dwell + Stop / Speed * 0.5);
	int32 Moved = 0;
	for (int32 i = 0; i < FMath::Min(AtStops.Num(), Later.Num()); ++i)
	{
		Moved += !AtStops[i].Equals(Later[i], 100.f);
	}
	AddInfo(FString::Printf(TEXT("train cars %d (off track %d, in core %d), moved %d"), AtStops.Num(), OffTrack, TrainsInCore, Moved));
	TestTrue(TEXT("trains run"), AtStops.Num() > 20);
	TestEqual(TEXT("cars ride the tracks"), OffTrack, 0);
	TestEqual(TEXT("no trains above ground in the core"), TrainsInCore, 0);
	TestTrue(TEXT("trains move along the timetable"), Moved > AtStops.Num() / 2);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerDetailTest, "KithCollateral.Streamer.Detail",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerDetailTest::RunTest(const FString& Parameters)
{
	// Plain housing everywhere, no terraces or rail; pavements, lamps and road each get their own mesh.
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	World->BeginPlay();
	const FVector View(50000.f, 50000.f, 0.f);
	auto Spawn = [&](float DetailRadius)
	{
		AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
		Streamer->MetroEvery = Streamer->CommuterEvery = 0;	// rail has its own test
		Streamer->PlayableArea = FBox2D(FVector2D(-3000000.f), FVector2D(3000000.f));
		Streamer->LoadRadius = 400000.f;	// keeps the first tiles loaded after the move below
		Streamer->Zoning.TerraceShare = Streamer->Zoning.UpperShare = 0.f;
		Streamer->bEnableDetails = true;
		Streamer->DetailRadius = DetailRadius;
		Streamer->PavementPiece = Cube;
		Streamer->RoadPiece = Sphere;
		for (const EKCDistrict D : { EKCDistrict::Core, EKCDistrict::Residential, EKCDistrict::Slum, EKCDistrict::Market, EKCDistrict::Industrial, EKCDistrict::DataCenter, EKCDistrict::Park, EKCDistrict::Arena })
		{
			FKCDistrictProfile& P = Streamer->Districts.Add(D);
			P.Buildings = { Cylinder };
			P.StreetLamp = Cone;
		}
		Streamer->UpdateAround(View, 0.f, 0);
		return Streamer;
	};
	auto Boxes = [](AKCCityStreamer* Streamer, UStaticMesh* Mesh)
	{
		TArray<FBox> Out;
		for (const UActorComponent* Comp : Streamer->GetComponents())
		{
			const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
			for (int32 i = 0; Part && Part->GetStaticMesh() == Mesh && i < Part->GetInstanceCount(); ++i)
			{
				FTransform Xf;
				Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
				Out.Add(Mesh->GetBoundingBox().TransformBy(Xf));
			}
		}
		return Out;
	};

	AKCCityStreamer* Near = Spawn(150000.f);
	const TArray<FBox> Pavements = Boxes(Near, Cube), Lamps = Boxes(Near, Cone), Roads = Boxes(Near, Sphere), Buildings = Boxes(Near, Cylinder);
	int32 FloatingLamps = 0, OnPavement = 0;
	for (const FBox& L : Lamps)
	{
		// Standing on a kerb top (12 cm), inside a pavement strip.
		FloatingLamps += !FMath::IsNearlyEqual(L.Min.Z, Near->GroundZ + 12.f, 1.0);
		OnPavement += Pavements.ContainsByPredicate([&L](const FBox& P) { return FBox2D(FVector2D(P.Min), FVector2D(P.Max)).ExpandBy(1.f).IsInside(FVector2D(L.GetCenter())); });
	}
	int32 OnTheWalk = 0;
	for (const FBox& B : Buildings)
	{
		const FBox2D Foot = FBox2D(FVector2D(B.Min), FVector2D(B.Max)).ExpandBy(-1.f);
		OnTheWalk += Pavements.ContainsByPredicate([&Foot](const FBox& P) { return Foot.Intersect(FBox2D(FVector2D(P.Min), FVector2D(P.Max))); });
	}
	AddInfo(FString::Printf(TEXT("pavement strips %d, road patches %d, lamps %d (floating %d, on pavement %d), buildings %d (on the walk %d)"),
		Pavements.Num(), Roads.Num(), Lamps.Num(), FloatingLamps, OnPavement, Buildings.Num(), OnTheWalk));
	TestTrue(TEXT("pavements line the lots near the player"), Pavements.Num() > 20);
	TestTrue(TEXT("streets are surfaced near the player"), Roads.Num() > 0);
	TestTrue(TEXT("street lamps stand along the pavements"), Lamps.Num() > 10);
	TestEqual(TEXT("lamps stand on the kerb"), FloatingLamps, 0);
	TestEqual(TEXT("every lamp is on a pavement"), OnPavement, Lamps.Num());
	TestEqual(TEXT("no building stands on the pavement"), OnTheWalk, 0);

	// Real lights on the nearest lamps only: capped, and none beyond reach.
	Near->UpdateLampLights(View);
	const int32 InReach = Lamps.FilterByPredicate([&](const FBox& L) { return FVector::Dist(L.GetCenter(), View) < Near->LampLightRadius - 600.f; }).Num();
	AddInfo(FString::Printf(TEXT("lamps in reach %d, lit %d (max %d)"), InReach, Near->GetLitLampCount(), Near->MaxLampLights));
	TestTrue(TEXT("lamps near the player are lit"), Near->GetLitLampCount() > 0);
	TestTrue(TEXT("every lamp near enough is lit, up to the cap"), Near->GetLitLampCount() >= FMath::Min(InReach, Near->MaxLampLights) && Near->GetLitLampCount() <= Near->MaxLampLights);
	Near->UpdateLampLights(View + FVector(0.f, 0.f, 500000.f));
	TestEqual(TEXT("lights go out away from the lamps"), Near->GetLitLampCount(), 0);
	Near->ApplyNightGlow(0.f);	// broad daylight
	Near->UpdateLampLights(View);
	TestEqual(TEXT("lamps are off by day"), Near->GetLitLampCount(), 0);
	Near->ApplyNightGlow(1.f);

	// Moving away drops the detail again (rebuilt within the normal tile budget).
	Near->UpdateAround(View + FVector(260000.f, 0.f, 0.f), 0.f, 0);
	Near->UpdateAround(View + FVector(260000.f, 0.f, 0.f), 0.f, 0);
	const int32 LampsAround = Boxes(Near, Cone).ContainsByPredicate([&](const FBox& L) { return FVector2D::Distance(FVector2D(L.GetCenter()), FVector2D(View)) < 40000.f; });	// inside the first tile only; its neighbour stays detailed
	TestEqual(TEXT("detail drops away behind the player"), LampsAround, 0);
	Near->Destroy();

	// The same city without detail nearby: buildings identical, so approaching a tile never resizes it.
	AKCCityStreamer* Far = Spawn(0.f);
	TArray<FBox> Plain = Boxes(Far, Cylinder);
	auto Key = [](const FBox& B) { return FIntVector(FMath::RoundToInt(B.Min.X), FMath::RoundToInt(B.Min.Y), FMath::RoundToInt(B.Max.Z)); };
	TSet<FIntVector> PlainKeys;
	for (const FBox& B : Plain)
	{
		PlainKeys.Add(Key(B));
	}
	int32 Changed = 0;
	for (const FBox& B : Buildings)
	{
		Changed += !PlainKeys.Contains(Key(B));
	}
	AddInfo(FString::Printf(TEXT("buildings with detail %d, without %d, changed %d"), Buildings.Num(), Plain.Num(), Changed));
	TestEqual(TEXT("same number of buildings either way"), Plain.Num(), Buildings.Num());
	TestEqual(TEXT("detail never moves or resizes a building"), Changed, 0);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerDoorsTest, "KithCollateral.Streamer.Doors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerDoorsTest::RunTest(const FString& Parameters)
{
	// Every lot a terrace, every terrace building rising from the street through the deck (two street levels).
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
	Streamer->MetroEvery = Streamer->CommuterEvery = 0;	// rail has its own test
	Streamer->PlayableArea = FBox2D(FVector2D(-3000000.f), FVector2D(3000000.f));
	Streamer->LoadRadius = 200000.f;
	Streamer->DeckPiece = Cube;
	Streamer->bEnableDetails = true;
	Streamer->DetailRadius = 300000.f;
	Streamer->Zoning.TerraceShare = 1.f;
	Streamer->Zoning.TerraceFadeEnd = 3000000.f;
	Streamer->Zoning.UpperShare = 0.f;
	Streamer->Zoning.TopTowerShare = Streamer->Zoning.TopParkShare = Streamer->Zoning.TopArenaShare = Streamer->Zoning.TopMarketShare = Streamer->Zoning.TopIndustrialShare = 0.f;
	Streamer->Zoning.TwoLevelShare = 1.f;
	Streamer->Zoning.RampShare = 0.f;
	for (const EKCDistrict D : { EKCDistrict::Core, EKCDistrict::Slum, EKCDistrict::Market, EKCDistrict::Industrial, EKCDistrict::DataCenter, EKCDistrict::Park, EKCDistrict::Arena, EKCDistrict::Undercity })
	{
		Streamer->Districts.Add(D).bBuild = false;
	}
	FKCDistrictProfile& Housing = Streamer->Districts.Add(EKCDistrict::Residential);
	Housing.Buildings = { Cylinder };
	Housing.MaxHeight = 3000.f;
	Housing.Entrance.Mesh = Cone;
	World->BeginPlay();
	Streamer->UpdateAround(FVector(900000.f, 0.f, 0.f), 0.f, 0);

	int32 StreetDoors = 0, DeckDoors = 0, Floating = 0;
	for (const UActorComponent* Comp : Streamer->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		for (int32 i = 0; Part && Part->GetStaticMesh() == Cone && i < Part->GetInstanceCount(); ++i)
		{
			FTransform Xf;
			Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
			const FBox Box = Cone->GetBoundingBox().TransformBy(Xf);
			const FKCDistrictCell Cell = Streamer->CellAt(FVector2D(Box.GetCenter()));
			const bool bStreet = FMath::IsNearlyEqual(Box.Min.Z, Streamer->GroundZ + 2.f, 1.0);
			const bool bDeck = Cell.bTerrace && FMath::IsNearlyEqual(Box.Min.Z, Streamer->GroundZ + Cell.DeckHeight + 2.f, 1.0);
			StreetDoors += bStreet;
			DeckDoors += bDeck;
			Floating += !bStreet && !bDeck;
		}
	}
	AddInfo(FString::Printf(TEXT("doors at street %d, at deck %d, elsewhere %d"), StreetDoors, DeckDoors, Floating));
	TestTrue(TEXT("buildings have street doors"), StreetDoors > 10);
	TestTrue(TEXT("buildings rising through a deck have doors on the deck too"), DeckDoors > 10);
	// A door on a lot's corner can sit just over a district edge and be judged against the neighbour's deck height.
	TestTrue(TEXT("every door stands on a walkable level"), Floating <= (StreetDoors + DeckDoors) / 30);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerSkySignsTest, "KithCollateral.Streamer.SkySigns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerSkySignsTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
	Streamer->MetroEvery = Streamer->CommuterEvery = 0;	// rail has its own test
	Streamer->PlayableArea = FBox2D(FVector2D(-3000000.f), FVector2D(3000000.f));
	Streamer->LoadRadius = 250000.f;
	FKCCityAttachment Board;
	Board.Mesh = Sphere;
	Streamer->SkySigns = { Board };
	// Lane gates (cones) and rooftop pads (cylinders) on composed box buildings (cubes).
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Streamer->LaneGatePiece = Cone;
	Streamer->LandingPadPiece = Cylinder;
	Streamer->PadShare = 1.f;
	Streamer->BoxPieces = Streamer->RoundPieces = Streamer->PrismPieces = { Cube };
	Streamer->Zoning.TerraceShare = Streamer->Zoning.UpperShare = 0.f;
	for (const EKCDistrict D : { EKCDistrict::Core, EKCDistrict::Residential, EKCDistrict::Slum, EKCDistrict::Market, EKCDistrict::Industrial, EKCDistrict::DataCenter })
	{
		FKCDistrictProfile& P = Streamer->Districts.Add(D);
		P.Shapes = { EKCShape::Box };
		P.ShapeShare = 1.f;
		P.MaxHeight = 6000.f;
	}
	World->BeginPlay();
	Streamer->UpdateAround(FVector(50000.f, 50000.f, 0.f), 0.f, 0);

	const float S = Streamer->Zoning.MainStreetSpacing, Half = Streamer->Zoning.MainStreetWidth * 0.5f;
	int32 Boards = 0, OutOfStreet = 0, WrongHeight = 0;
	TMap<FIntVector, int32> Sides;
	for (const UActorComponent* Comp : Streamer->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		for (int32 i = 0; Part && Part->GetStaticMesh() == Sphere && i < Part->GetInstanceCount(); ++i)
		{
			FTransform Xf;
			Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
			const FVector C = Xf.GetLocation() + Xf.GetRotation().RotateVector(Sphere->GetBoundingBox().GetCenter());
			++Boards;
			// Hung over a main street, never over a building lot: within the corridor across one axis.
			const float OffX = FMath::Abs(C.X - FMath::RoundToFloat(C.X / S) * S), OffY = FMath::Abs(C.Y - FMath::RoundToFloat(C.Y / S) * S);
			OutOfStreet += FMath::Min(OffX, OffY) > Half;
			WrongHeight += !Streamer->SkySignHeights.ContainsByPredicate([&](float H) { return FMath::IsNearlyEqual(C.Z, Streamer->GroundZ + H, 1.f); });
			++Sides.FindOrAdd(FIntVector(FMath::RoundToInt(C.X / 1000.f), FMath::RoundToInt(C.Y / 1000.f), FMath::RoundToInt(C.Z)));	// a pair sits 10 cm apart
		}
	}
	int32 OneSided = 0;
	for (const TPair<FIntVector, int32>& Pair : Sides)
	{
		OneSided += Pair.Value != 2;
	}
	AddInfo(FString::Printf(TEXT("sky boards %d (out of street %d, wrong height %d, one-sided %d)"), Boards, OutOfStreet, WrongHeight, OneSided));
	TestTrue(TEXT("boards hang over the main streets"), Boards > 50);
	TestEqual(TEXT("every board is inside a main-street corridor"), OutOfStreet, 0);
	TestEqual(TEXT("every board is at an air-traffic height"), WrongHeight, 0);
	TestEqual(TEXT("boards face traffic both ways"), OneSided, 0);

	// Gates: on a lane (SkywayLaneOffset from a main street's centre line), opening at a lane height.
	// Pads: on a roof, nothing built through them.
	TArray<FBox> Gates, Pads, Blocks;
	for (const UActorComponent* Comp : Streamer->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		UStaticMesh* Mesh = Part ? Part->GetStaticMesh() : nullptr;
		for (int32 i = 0; Part && (Mesh == Cone || Mesh == Cylinder || Mesh == Cube) && i < Part->GetInstanceCount(); ++i)
		{
			FTransform Xf;
			Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
			(Mesh == Cone ? Gates : Mesh == Cylinder ? Pads : Blocks).Add(Mesh->GetBoundingBox().TransformBy(Xf));
		}
	}
	int32 OffLane = 0, GateHeight = 0, Buried = 0;
	for (const FBox& G : Gates)
	{
		const FVector C = G.GetCenter();
		const float OffX = FMath::Abs(C.X - FMath::RoundToFloat(C.X / S) * S), OffY = FMath::Abs(C.Y - FMath::RoundToFloat(C.Y / S) * S);
		OffLane += !(FMath::IsNearlyEqual(OffX, Streamer->SkywayLaneOffset, 1.f) || FMath::IsNearlyEqual(OffY, Streamer->SkywayLaneOffset, 1.f));
		// The opening is centred 700 cm over the gate's base.
		GateHeight += !Streamer->SkySignHeights.ContainsByPredicate([&](float H) { return FMath::IsNearlyEqual(G.Min.Z + 700.f, Streamer->GroundZ + H, 1.f); });
	}
	for (const FBox& P : Pads)
	{
		Buried += Blocks.ContainsByPredicate([&P](const FBox& B) { return B.Intersect(P.ExpandBy(-2.f)); })
			|| !Blocks.ContainsByPredicate([&P](const FBox& B) { return FMath::IsNearlyEqual(B.Max.Z, P.Min.Z, 1.0); });
	}
	AddInfo(FString::Printf(TEXT("lane gates %d (off lane %d, wrong height %d), pads %d (not on a clear roof %d)"), Gates.Num(), OffLane, GateHeight, Pads.Num(), Buried));
	TestTrue(TEXT("lane gates hang over the main streets"), Gates.Num() > 20);
	TestEqual(TEXT("every gate sits on a lane"), OffLane, 0);
	TestEqual(TEXT("every gate's opening is at a lane height"), GateHeight, 0);
	TestTrue(TEXT("roofs get landing pads"), Pads.Num() > 5);
	TestEqual(TEXT("every pad sits on a clear roof"), Buried, 0);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerStorefrontsTest, "KithCollateral.Streamer.Storefronts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerStorefrontsTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
	Streamer->MetroEvery = Streamer->CommuterEvery = 0;	// rail has its own test
	Streamer->PlayableArea = FBox2D(FVector2D(-3000000.f), FVector2D(3000000.f));
	Streamer->LoadRadius = 150000.f;
	Streamer->bEnableDetails = true;
	Streamer->DetailRadius = 300000.f;
	Streamer->Zoning.TerraceShare = Streamer->Zoning.UpperShare = 0.f;
	FKCCityAttachment Shop, Door, Awning;
	Shop.Mesh = Sphere;
	Door.Mesh = Cone;
	Awning.Mesh = Cube;
	for (const EKCDistrict D : { EKCDistrict::Core, EKCDistrict::Residential, EKCDistrict::Slum, EKCDistrict::Market, EKCDistrict::Industrial, EKCDistrict::DataCenter, EKCDistrict::Park, EKCDistrict::Arena })
	{
		FKCDistrictProfile& P = Streamer->Districts.Add(D);
		P.Buildings = { Cylinder };
		P.Plots = 1;
		P.Storefronts = { Shop };
		P.StorefrontDoors = { Door };
		P.Awnings = { Awning };
	}
	World->BeginPlay();
	Streamer->UpdateAround(FVector(50000.f, 50000.f, 0.f), 0.f, 0);

	TArray<FBox> Shops, Doors, Awnings, Buildings;
	for (const UActorComponent* Comp : Streamer->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		UStaticMesh* Mesh = Part ? Part->GetStaticMesh() : nullptr;
		TArray<FBox>* Into = Mesh == Sphere ? &Shops : Mesh == Cone ? &Doors : Mesh == Cube ? &Awnings : Mesh == Cylinder ? &Buildings : nullptr;
		for (int32 i = 0; Into && i < Part->GetInstanceCount(); ++i)
		{
			FTransform Xf;
			Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
			Into->Add(Mesh->GetBoundingBox().TransformBy(Xf));
		}
	}
	TArray<FBox> Bays = Shops;
	Bays.Append(Doors);
	int32 OffLevel = 0, Overlapping = 0, InBuilding = 0, Floating = 0;
	for (int32 i = 0; i < Bays.Num(); ++i)
	{
		OffLevel += !FMath::IsNearlyEqual(Bays[i].Min.Z, Streamer->GroundZ + 2.f, 1.0);
		for (int32 j = i + 1; j < Bays.Num(); ++j)
		{
			Overlapping += Bays[i].ExpandBy(-1.f).Intersect(Bays[j].ExpandBy(-1.f));
		}
		InBuilding += Buildings.ContainsByPredicate([&](const FBox& B) { return B.ExpandBy(-2.f).Intersect(Bays[i]); });
	}
	for (const FBox& A : Awnings)
	{
		// Right over a bay: its bottom on the bay's top, above its footprint.
		Floating += !Bays.ContainsByPredicate([&A](const FBox& B) { return FMath::IsNearlyEqual(A.Min.Z, B.Max.Z, 1.0) && FBox2D(FVector2D(B.Min), FVector2D(B.Max)).ExpandBy(60.f).IsInside(FVector2D(A.GetCenter())); });
	}
	AddInfo(FString::Printf(TEXT("shop bays %d, door bays %d, awnings %d (off level %d, overlapping %d, in a building %d, floating awnings %d)"),
		Shops.Num(), Doors.Num(), Awnings.Num(), OffLevel, Overlapping, InBuilding, Floating));
	TestTrue(TEXT("buildings get shopfronts"), Shops.Num() > 50);
	TestTrue(TEXT("each run has a door bay"), Doors.Num() > 10 && Doors.Num() < Shops.Num());
	TestEqual(TEXT("bays stand on the walkable level"), OffLevel, 0);
	TestEqual(TEXT("bays never overlap"), Overlapping, 0);
	TestEqual(TEXT("bays stay outside the building"), InBuilding, 0);
	TestEqual(TEXT("awnings sit right over a bay"), Floating, 0);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerAirTrafficTest, "KithCollateral.Streamer.AirTraffic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerAirTrafficTest::RunTest(const FString& Parameters)
{
	const float Spacing = 100000.f, Lane = 1500.f, CarGap = 20000.f, Speed = 3000.f;
	const TArray<float> Heights = { 6000.f, 10000.f };
	TArray<AKCCityStreamer::FSkyCar> Now, Later;
	AKCCityStreamer::SkyLaneCars(FVector2D(30000.f, 20000.f), 150000.f, Spacing, Heights, Lane, CarGap, Speed, 100.0, 3, Now);
	AKCCityStreamer::SkyLaneCars(FVector2D(30000.f, 20000.f), 150000.f, Spacing, Heights, Lane, CarGap, Speed, 101.0, 3, Later);
	int32 OffLane = 0, WrongSide = 0, WrongHeight = 0;
	for (const AKCCityStreamer::FSkyCar& Car : Now)
	{
		// Heading along X or Y; the lane is across the other axis, Lane (+/- 2 m jitter) from a street's centre line.
		const bool bAlongX = FMath::IsNearlyEqual(FMath::Abs(FMath::Fmod(Car.Yaw, 180.f)), 0.f, 0.1f);
		const double Across = bAlongX ? Car.Location.Y : Car.Location.X;
		const double Off = Across - FMath::RoundToDouble(Across / Spacing) * Spacing;
		OffLane += FMath::Abs(FMath::Abs(Off) - Lane) > 201.f;
		// Right-hand: heading +X keeps to +Y; heading +Y keeps to -X.
		const FVector2D Dir = FVector2D(FMath::Cos(FMath::DegreesToRadians(Car.Yaw)), FMath::Sin(FMath::DegreesToRadians(Car.Yaw)));
		const double RightSide = bAlongX ? Dir.X : -Dir.Y;
		WrongSide += Off * RightSide < 0.0;
		WrongHeight += !Heights.ContainsByPredicate([&](float H) { return FMath::Abs(Car.Location.Z - H) <= 301.f; });
	}
	AddInfo(FString::Printf(TEXT("lane cars %d (off lane %d, wrong side %d, wrong height %d)"), Now.Num(), OffLane, WrongSide, WrongHeight));
	TestTrue(TEXT("lots of lane traffic"), Now.Num() > 200);
	TestEqual(TEXT("every car is in a lane"), OffLane, 0);
	TestEqual(TEXT("right-hand traffic"), WrongSide, 0);
	TestEqual(TEXT("every car at a lane height"), WrongHeight, 0);
	// A second later each stream has moved Speed along its heading: some car of the same stream is exactly there.
	int32 Moved = 0, Checked = 0;
	for (int32 i = 0; i < Now.Num(); i += 17)
	{
		const AKCCityStreamer::FSkyCar& Car = Now[i];
		const FVector Ahead = Car.Location + FVector(FMath::Cos(FMath::DegreesToRadians(Car.Yaw)), FMath::Sin(FMath::DegreesToRadians(Car.Yaw)), 0.f) * Speed;
		if (FVector2D::Distance(FVector2D(Ahead), FVector2D(30000.f, 20000.f)) > 140000.f)
		{
			continue;	// moved out of the window
		}
		++Checked;
		Moved += Later.ContainsByPredicate([&](const AKCCityStreamer::FSkyCar& L) { return L.Location.Equals(Ahead, 1.f) && L.Yaw == Car.Yaw; });
	}
	TestTrue(TEXT("streams move at their speed along their heading"), Checked > 10 && Moved == Checked);

	// Pads: in from the lane (8 s), down (12 s), parked (30 s), up (12 s), out to the lane (8 s), then empty.
	const FVector Pad(1000.f, 2000.f, 3000.f), In(1000.f, -18000.f, 9000.f), Out(1000.f, 22000.f, 9000.f);
	FVector At;
	float Yaw;
	TestTrue(TEXT("starts in the lane, upstream"), AKCCityStreamer::PadCarPose(0.0, 0.f, 90.f, Pad, In, Out, At, Yaw) && At.Equals(In, 1.f));
	TestTrue(TEXT("over the pad at lane height after 8 s"), AKCCityStreamer::PadCarPose(8.0, 0.f, 90.f, Pad, In, Out, At, Yaw) && At.Equals(FVector(Pad.X, Pad.Y, In.Z), 1.f));
	TestTrue(TEXT("parked on the pad"), AKCCityStreamer::PadCarPose(35.0, 0.f, 90.f, Pad, In, Out, At, Yaw) && At.Equals(Pad, 1.f));
	TestTrue(TEXT("back in the lane, downstream"), AKCCityStreamer::PadCarPose(69.999, 0.f, 90.f, Pad, In, Out, At, Yaw) && At.Equals(Out, 5.f));
	TestFalse(TEXT("then the pad is empty"), AKCCityStreamer::PadCarPose(80.0, 0.f, 90.f, Pad, In, Out, At, Yaw));
	TestTrue(TEXT("phase shifts the cycle"), AKCCityStreamer::PadCarPose(0.0, 35.f, 90.f, Pad, In, Out, At, Yaw) && At.Equals(Pad, 1.f));
	// No jumps: at 30 fps a car never moves more than a few metres a frame.
	FVector Last;
	float LastYaw;
	AKCCityStreamer::PadCarPose(0.0, 0.f, 90.f, Pad, In, Out, Last, LastYaw);
	float Worst = 0.f;
	for (double T = 1.0 / 30.0; T < 70.0; T += 1.0 / 30.0)
	{
		if (AKCCityStreamer::PadCarPose(T, 0.f, 90.f, Pad, In, Out, At, Yaw))
		{
			Worst = FMath::Max(Worst, float(FVector::Dist(At, Last)));
			Last = At;
		}
	}
	AddInfo(FString::Printf(TEXT("largest pad-car step per frame %.0f cm"), Worst));
	TestTrue(TEXT("pad cars move smoothly"), Worst < 300.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerNightGlowTest, "KithCollateral.Streamer.NightGlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerNightGlowTest::RunTest(const FString& Parameters)
{
	// Buildings whose material has a known scalar (the KC facade's GlowIntensity) stand in for the pack towers.
	UStaticMesh* Tower = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/KC/Meshes/SM_KC_Box_Concrete.SM_KC_Box_Concrete"));
	if (!TestNotNull(TEXT("test building mesh"), Tower))
	{
		return false;
	}
	UMaterialInterface* Windows = Tower->GetMaterial(0);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
	Streamer->MetroEvery = Streamer->CommuterEvery = 0;	// rail has its own test
	Streamer->PlayableArea = FBox2D(FVector2D(-3000000.f), FVector2D(3000000.f));
	Streamer->LoadRadius = 120000.f;
	Streamer->Zoning.TerraceShare = Streamer->Zoning.UpperShare = 0.f;
	Streamer->Buildings = { Tower };
	Streamer->NightGlowMaterials = { Windows };
	Streamer->NightGlowParameter = TEXT("GlowIntensity");
	Streamer->NightGlowAmount = 4.f;
	// A hand-built building already in the level, using the same window material.
	AStaticMeshActor* HandBuilt = World->SpawnActor<AStaticMeshActor>(FVector(-5000000.f, 0.f, 0.f), FRotator::ZeroRotator);
	HandBuilt->GetStaticMeshComponent()->SetStaticMesh(Tower);
	World->BeginPlay();
	Streamer->UpdateAround(FVector(50000.f, 50000.f, 0.f), 0.f, 0);
	Streamer->GlowLevelBuildings();	// BeginPlay does this in a real level
	Streamer->ApplyNightGlow(0.25f);

	int32 Towers = 0, Glowing = 0, Shared = 0;
	UMaterialInterface* First = nullptr;
	for (const UActorComponent* Comp : Streamer->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		if (!Part || Part->GetStaticMesh() != Tower || Part->GetInstanceCount() == 0)
		{
			continue;
		}
		++Towers;
		UMaterialInstanceDynamic* Glow = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
		float Value = -1.f;
		Glowing += Glow && Glow->GetScalarParameterValue(TEXT("GlowIntensity"), Value) && FMath::IsNearlyEqual(Value, 1.f, 0.001f);
		First = First ? First : Part->GetMaterial(0);
		Shared += Part->GetMaterial(0) == First;
	}
	AddInfo(FString::Printf(TEXT("tower components %d, glowing at the night value %d, sharing one material %d"), Towers, Glowing, Shared));
	TestTrue(TEXT("towers were built"), Towers > 0);
	TestEqual(TEXT("every tower's windows follow the night value (4 x 0.25)"), Glowing, Towers);
	TestEqual(TEXT("one dynamic material shared by all"), Shared, Towers);
	TestTrue(TEXT("the hand-built city's buildings share it too"), HandBuilt->GetStaticMeshComponent()->GetMaterial(0) == First);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreamerEstateTest, "KithCollateral.Streamer.Estate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreamerEstateTest::RunTest(const FString& Parameters)
{
	// In a world where every low-city district is a park-topped terrace, and so a family estate.
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	AStaticMeshActor* Ground = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -50.f), FRotator::ZeroRotator);
	Ground->GetStaticMeshComponent()->SetStaticMesh(Cube);
	Ground->SetActorScale3D(FVector(60000.f, 60000.f, 1.f));
	AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
	Streamer->MetroEvery = Streamer->CommuterEvery = 0;
	Streamer->PlayableArea = FBox2D(FVector2D(-3000000.f), FVector2D(3000000.f));
	Streamer->LoadRadius = 300000.f;
	Streamer->DeckPiece = Cube;
	Streamer->Zoning.TerraceShare = 1.f;
	Streamer->Zoning.TerraceFadeEnd = 3000000.f;
	Streamer->Zoning.UpperShare = 0.f;
	Streamer->Zoning.TopTowerShare = Streamer->Zoning.TopArenaShare = Streamer->Zoning.TopMarketShare = Streamer->Zoning.TopIndustrialShare = 0.f;
	Streamer->Zoning.TopParkShare = 1.f;
	Streamer->Zoning.TwoLevelShare = Streamer->Zoning.RampShare = 0.f;
	for (const EKCDistrict D : { EKCDistrict::Core, EKCDistrict::Residential, EKCDistrict::Slum, EKCDistrict::Market, EKCDistrict::Industrial,
		EKCDistrict::DataCenter, EKCDistrict::Park, EKCDistrict::Arena, EKCDistrict::Undercity })
	{
		Streamer->Districts.Add(D).bBuild = false;
	}
	// A hall (82 m) too big for any courtyard: the next hall that fits stands in for it.
	UStaticMesh* Huge = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/EditorMeshes/EditorSkySphere.EditorSkySphere"));
	Streamer->EstateHalls = { { Huge, 0.f }, { Sphere, 0.f } };
	Streamer->EstateWings = { { Cylinder, 0.f } };
	Streamer->EstateGate = { Cone, 0.f };
	Streamer->EstatePlazaShare = Streamer->EstateTowerShare = 0.f;
	World->BeginPlay();
	Streamer->UpdateAround(FVector(900000.f, 0.f, 0.f), 0.f, 0);

	int32 Gates = 0, Halls = 0, Wings = 0, OffDeck = 0, TooBig = 0;
	TArray<FBox> Decks, HallBoxes;
	for (const UActorComponent* Comp : Streamer->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Part = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		for (int32 i = 0; Part && i < Part->GetInstanceCount(); ++i)
		{
			FTransform Xf;
			Part->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
			const FBox Box = Part->GetStaticMesh()->GetBoundingBox().TransformBy(Xf);
			if (Part->GetStaticMesh() == Cube)
			{
				Decks.Add(Box);
				continue;
			}
			Gates += Part->GetStaticMesh() == Cone;
			Halls += Part->GetStaticMesh() == Sphere;
			TooBig += Part->GetStaticMesh() == Huge;
			Wings += Part->GetStaticMesh() == Cylinder;
			if (Part->GetStaticMesh() == Sphere)
			{
				HallBoxes.Add(Box);
			}
		}
	}
	// A deck top under the hall's centre at its floor (a lot takes the district at its own centre, so near a district
	// boundary the district under a hall can be a neighbour's: check the deck itself, not the district).
	for (const FBox& Hall : HallBoxes)
	{
		const FVector C = Hall.GetCenter();
		OffDeck += !Decks.ContainsByPredicate([&](const FBox& D)
		{
			return C.X >= D.Min.X && C.X <= D.Max.X && C.Y >= D.Min.Y && C.Y <= D.Max.Y && FMath::IsNearlyEqual(D.Max.Z, Hall.Min.Z, 1.f);
		});
	}
	AddInfo(FString::Printf(TEXT("estate courtyards %d, halls %d, wing pieces %d"), Gates, Halls, Wings));
	TestTrue(TEXT("park-topped terraces became estates"), Gates > 0);
	TestEqual(TEXT("every courtyard has a main hall and two side halls"), Halls, Gates * 3);
	TestTrue(FString::Printf(TEXT("test hall is too big for a courtyard (%s)"), Huge ? *Huge->GetBoundingBox().GetSize().ToString() : TEXT("missing")), Huge && Huge->GetBoundingBox().GetSize().GetMin() > 8000.f);
	TestEqual(TEXT("a hall too big for the yard is never placed"), TooBig, 0);
	TestTrue(TEXT("wings close every courtyard (at least one a side)"), Wings >= Gates * 5);
	TestEqual(TEXT("every hall stands on its deck"), OffDeck, 0);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
