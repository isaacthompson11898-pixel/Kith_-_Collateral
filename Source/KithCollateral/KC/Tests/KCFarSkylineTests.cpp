#include "Misc/AutomationTest.h"
#include "KC/KCFarSkyline.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCFarSkylineTest, "KithCollateral.FarSkyline.Cell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCFarSkylineTest::RunTest(const FString& Parameters)
{
	const FBox2D Cell(FVector2D(100000.f, -50000.f), FVector2D(125000.f, -25000.f));
	TArray<FBox> Full, Again, None;
	AKCFarSkyline::TowersForCell(Cell, 7, 1.f, 1200.f, 30000.f, -50.f, 0.6f, Full);
	AKCFarSkyline::TowersForCell(Cell, 7, 1.f, 1200.f, 30000.f, -50.f, 0.6f, Again);
	AKCFarSkyline::TowersForCell(Cell, 7, 0.f, 1200.f, 30000.f, -50.f, 0.6f, None);
	TestEqual(TEXT("a sure cell gets a tower in each quarter"), Full.Num(), 4);
	TestEqual(TEXT("an empty-chance cell stays empty"), None.Num(), 0);

	bool bInQuarter = true, bHeights = true, bSame = Full.Num() == Again.Num();
	const FVector2D Quarter = Cell.GetSize() * 0.5f;
	for (int32 i = 0; i < Full.Num(); ++i)
	{
		const FBox& B = Full[i];
		// With every slot kept, tower i stands in quarter i, so towers never overlap and never leave the cell.
		const FVector2D QMin = Cell.Min + Quarter * FVector2D(i % 2, i / 2), QMax = QMin + Quarter;
		bInQuarter &= B.Min.X >= QMin.X - 0.1 && B.Min.Y >= QMin.Y - 0.1 && B.Max.X <= QMax.X + 0.1 && B.Max.Y <= QMax.Y + 0.1;
		bHeights &= FMath::IsNearlyEqual(B.Min.Z, -50.0, 0.1) && B.GetSize().Z >= 1200.f - 0.1f && B.GetSize().Z <= 30000.f + 0.1f;
		bSame &= i < Again.Num() && B == Again[i];
	}
	TestTrue(TEXT("each tower in its own quarter of the cell (inside it, no overlaps)"), bInQuarter);
	TestTrue(TEXT("towers stand on the ground, within the height range"), bHeights);
	TestTrue(TEXT("the same cell always gets the same towers"), bSame);
	return true;
}

#endif
