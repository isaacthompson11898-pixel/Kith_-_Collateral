#include "Misc/AutomationTest.h"
#include "KC/KCCityBlockout.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCBlockoutLotsTest, "KithCollateral.Blockout.Lots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCBlockoutLotsTest::RunTest(const FString& Parameters)
{
	const FVector2D Extent(20000.f, 30000.f); // 400 x 600 m deck
	FKCBlockoutLayout Layout;
	const TArray<FBox2D> Lots = AKCCityBlockout::ComputeLots(Extent, Layout, 42);
	TestTrue(TEXT("a deck gets plenty of lots"), Lots.Num() > 40);

	const FBox2D Area(-Extent, Extent);
	bool bInside = true, bApart = true;
	for (int32 i = 0; i < Lots.Num(); ++i)
	{
		bInside &= Area.IsInside(Lots[i]);
		for (int32 j = i + 1; j < Lots.Num(); ++j)
		{
			// Lots never overlap: pavements keep at least 2 x Pavement between neighbours.
			bApart &= !Lots[i].ExpandBy(Layout.Pavement - 1.f).Intersect(Lots[j].ExpandBy(Layout.Pavement - 1.f));
		}
	}
	TestTrue(TEXT("all lots inside the area"), bInside);
	TestTrue(TEXT("lots keep their pavements apart"), bApart);

	TestEqual(TEXT("same seed, same city"), AKCCityBlockout::ComputeLots(Extent, Layout, 42).Num(), Lots.Num());
	return true;
}

#endif
