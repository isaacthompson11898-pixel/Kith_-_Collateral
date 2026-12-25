#include "Misc/AutomationTest.h"
#include "KC/KCBuildingLayout.h"
#include "KC/KCFacade.h"
#include "KC/KCStreetLayout.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FKCBuildingFootprint MakeRect(double Width, double Depth, float Height)
	{
		FKCBuildingFootprint Footprint;
		Footprint.Points = { FVector2D(0.0, 0.0), FVector2D(Width, 0.0), FVector2D(Width, Depth), FVector2D(0.0, Depth) };
		Footprint.Height = Height;
		Footprint.EntrancePoint = FVector2D(Width * 0.5, 0.0);
		return Footprint;
	}

	FKCBuildingFootprint MakeLShape()
	{
		FKCBuildingFootprint Footprint;
		Footprint.Points = { FVector2D(0.0, 0.0), FVector2D(4000.0, 0.0), FVector2D(4000.0, 1600.0), FVector2D(1600.0, 1600.0), FVector2D(1600.0, 4400.0), FVector2D(0.0, 4400.0) };
		Footprint.Height = 2100.f;
		Footprint.EntrancePoint = FVector2D(0.0, 3000.0);
		return Footprint;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCBuildingTiersTest, "KithCollateral.Building.Tiers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCBuildingTiersTest::RunTest(const FString& Parameters)
{
	const FKCBuildingParams Params = FKCBuildingParams();
	FString Error;

	TestTrue(TEXT("under one cell builds nothing"), FKCBuildingGenerator::Generate(MakeRect(200.0, 200.0, 400.f), Params).Tier == EKCLayoutTier::None);

	const FKCBuildingLayout Shack = FKCBuildingGenerator::Generate(MakeRect(600.0, 430.0, 1400.f), Params);
	TestTrue(TEXT("too small for the core is a single room"), Shack.Tier == EKCLayoutTier::SingleRoom);
	TestEqual(TEXT("single room is one storey whatever the height"), Shack.Floors.Num(), 1);
	TestTrue(TEXT("single room is valid"), FKCBuildingGenerator::Validate(Shack, Error));

	const FKCBuildingLayout Small = FKCBuildingGenerator::Generate(MakeRect(900.0, 450.0, 1050.f), Params);
	TestTrue(TEXT("core fits but floor is small: core and lobby"), Small.Tier == EKCLayoutTier::CoreAndLobby);
	TestEqual(TEXT("storeys from height"), Small.Floors.Num(), 3);
	TestTrue(TEXT("core and lobby is valid"), FKCBuildingGenerator::Validate(Small, Error));

	const FKCBuildingLayout Tenement = FKCBuildingGenerator::Generate(MakeRect(470.0, 1830.0, 2800.f), Params);
	TestTrue(TEXT("a 4.7 m wide tenement gets an elevator, stairs and rooms"), Tenement.Tier == EKCLayoutTier::Full);
	TestTrue(TEXT("tenement is valid"), FKCBuildingGenerator::Validate(Tenement, Error));

	const FKCBuildingLayout Block = FKCBuildingGenerator::Generate(MakeRect(2400.0, 1600.0, 1400.f), Params);
	TestTrue(TEXT("full layout"), Block.Tier == EKCLayoutTier::Full);
	TestEqual(TEXT("1400 cm at 350 cm a storey is four floors"), Block.Floors.Num(), 4);
	TestTrue(TEXT("full layout has rooms"), Block.Floors[0].RoomCount > 0);
	TestTrue(TEXT("full layout is valid"), FKCBuildingGenerator::Validate(Block, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCBuildingStableTest, "KithCollateral.Building.SameFootprintSameLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCBuildingStableTest::RunTest(const FString& Parameters)
{
	const FKCBuildingParams Params = FKCBuildingParams();
	const FKCBuildingLayout A = FKCBuildingGenerator::Generate(MakeLShape(), Params);
	const FKCBuildingLayout B = FKCBuildingGenerator::Generate(MakeLShape(), Params);
	TestEqual(TEXT("same floors"), A.Floors.Num(), B.Floors.Num());
	for (int32 Floor = 0; Floor < A.Floors.Num() && Floor < B.Floors.Num(); ++Floor)
	{
		TestTrue(TEXT("same cells"), A.Floors[Floor].Cells == B.Floors[Floor].Cells);
		TestTrue(TEXT("same rooms"), A.Floors[Floor].RoomIds == B.Floors[Floor].RoomIds);
	}

	FKCBuildingFootprint Taller = MakeLShape();
	Taller.Height += 350.f;
	TestNotEqual(TEXT("a different exterior hashes differently"), FKCBuildingGenerator::HashFootprint(MakeLShape()), FKCBuildingGenerator::HashFootprint(Taller));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCBuildingCoreTest, "KithCollateral.Building.CoreLinesUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCBuildingCoreTest::RunTest(const FString& Parameters)
{
	const FKCBuildingLayout Layout = FKCBuildingGenerator::Generate(MakeLShape(), FKCBuildingParams());
	FString Error;
	TestTrue(TEXT("L-shaped building is valid"), FKCBuildingGenerator::Validate(Layout, Error));
	TestEqual(TEXT("2100 cm is six floors"), Layout.Floors.Num(), 6);
	for (int32 Floor = 0; Floor < Layout.Floors.Num(); ++Floor)
	{
		TestTrue(TEXT("elevator in the same cell on every floor"), Layout.CellAt(Floor, Layout.ElevatorCell) == EKCCellType::Elevator);
		TestTrue(TEXT("stairs in the same cells on every floor"),
			Layout.CellAt(Floor, Layout.StairCellA) == EKCCellType::Stairs && Layout.CellAt(Floor, Layout.StairCellB) == EKCCellType::Stairs);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCBuildingSweepTest, "KithCollateral.Building.ManyFootprintsValid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCBuildingSweepTest::RunTest(const FString& Parameters)
{
	// Every footprint that gets an interior must pass the layout rules, across sizes, cell sizes and room settings.
	int32 Failures = 0;
	int32 Step = 0;
	for (double Width = 400.0; Width <= 4100.0; Width += 370.0)
	{
		for (double Depth = 400.0; Depth <= 4300.0; Depth += 430.0)
		{
			++Step;
			FKCBuildingParams Params;
			Params.CellSize = 300.f + (Step * 37) % 300;
			Params.MaxRoomDepth = 1 + Step % 4;
			Params.MaxRoomCells = 1 + Step % 9;
			Params.MinRoomCells = 1 + Step % 3;
			FKCBuildingFootprint Footprint = MakeRect(Width, Depth, 400.f + (Step * 211) % 3000);
			Footprint.EntrancePoint = FVector2D((Step * 97) % static_cast<int32>(Width), (Step * 53) % static_cast<int32>(Depth));

			// Cut a corner out of every other footprint to make an L.
			if (Step % 2 == 0 && Width >= 1200.0 && Depth >= 1200.0)
			{
				const double CutX = Width * 0.5, CutY = Depth * 0.5;
				Footprint.Points = { FVector2D(0.0, 0.0), FVector2D(Width, 0.0), FVector2D(Width, CutY), FVector2D(CutX, CutY), FVector2D(CutX, Depth), FVector2D(0.0, Depth) };
			}

			const FKCBuildingLayout Layout = FKCBuildingGenerator::Generate(Footprint, Params);
			FString Error;
			if (Layout.Tier != EKCLayoutTier::None && !FKCBuildingGenerator::Validate(Layout, Error))
			{
				++Failures;
				AddError(FString::Printf(TEXT("%.0f x %.0f (step %d): %s"), Width, Depth, Step, *Error));
			}
		}
	}
	TestEqual(TEXT("every generated layout passes its checks"), Failures, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStreetTest, "KithCollateral.Building.StreetPlots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCStreetTest::RunTest(const FString& Parameters)
{
	const FKCStreetProfile Profile;
	const FVector2D Size(20000.0, 16000.0);
	const FKCNeighbourhood Area = FKCStreetGenerator::Generate(Profile, Size, 7);
	TestEqual(TEXT("same seed, same streets"), FKCStreetGenerator::Generate(Profile, Size, 7).Plots.Num(), Area.Plots.Num());
	TestTrue(TEXT("has buildings"), Area.Plots.Num() > 0);
	TestTrue(TEXT("has side streets and junctions"), Area.Streets.Num() > 4 && Area.TJunctions > 0);

	auto Overlap = [](const FBox2D& A, const FBox2D& B)
	{
		return A.Min.X < B.Max.X - 0.1 && B.Min.X < A.Max.X - 0.1 && A.Min.Y < B.Max.Y - 0.1 && B.Min.Y < A.Max.Y - 0.1;
	};
	bool bClear = true, bStreetsClear = true, bCorner = false;
	for (int32 i = 0; i < Area.Plots.Num(); ++i)
	{
		bCorner = bCorner || Area.Plots[i].bStreetAtLowX || Area.Plots[i].bStreetAtHighX;
		for (int32 j = 0; j < i; ++j)
		{
			bClear = bClear && !Overlap(Area.Plots[i].Bounds(), Area.Plots[j].Bounds());
		}
		for (const FBox2D& Street : Area.Streets)
		{
			bStreetsClear = bStreetsClear && !Overlap(Area.Plots[i].Bounds(), Street);
		}
	}
	TestTrue(TEXT("buildings never overlap"), bClear);
	TestTrue(TEXT("no building stands in a street"), bStreetsClear);
	TestTrue(TEXT("has corner buildings"), bCorner);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCFacadeTest, "KithCollateral.Building.ShopsAndSigns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCFacadeTest::RunTest(const FString& Parameters)
{
	const FKCBuildingLayout Layout = FKCBuildingGenerator::Generate(MakeRect(1090.0, 1760.0, 2800.f), FKCBuildingParams());
	FKCFacadeParams Params;
	const FKCFacade Facade = FKCFacadeGenerator::Generate(Layout, Params);
	TestTrue(TEXT("a street building has a shop"), Facade.Shops.Num() > 0);
	TestTrue(TEXT("the street door is not part of a shop"), Facade.FindShop(Layout.Entrance.Cell, Layout.Entrance.Dir) == nullptr);

	int32 Hanging = 0;
	bool bClear = true;
	for (const FKCSign& Sign : Facade.Signs)
	{
		Hanging += Sign.bHanging ? 1 : 0;
		bClear = bClear && (!Sign.bHanging || (Sign.Bottom >= Params.LowestSign && Sign.Reach <= Params.MaxSignReach));
	}
	TestTrue(TEXT("has hanging signs"), Hanging > 0);
	TestTrue(TEXT("hanging signs are above heads and within reach"), bClear);
	TestEqual(TEXT("same building, same signs"), FKCFacadeGenerator::Generate(Layout, Params).Signs.Num(), Facade.Signs.Num());

	bool bCornerDressed = false;
	for (const FKCSign& Sign : FKCFacadeGenerator::Generate(Layout, Params, { FIntPoint(1, 0) }).Signs)
	{
		bCornerDressed = bCornerDressed || Sign.Dir == FIntPoint(1, 0);
	}
	TestTrue(TEXT("a corner building has signs on its other street"), bCornerDressed);

	Params.bShopsAndSigns = false;
	TestEqual(TEXT("can be switched off"), FKCFacadeGenerator::Generate(Layout, Params).Signs.Num(), 0);
	return true;
}

#endif
