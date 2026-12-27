#include "Misc/AutomationTest.h"
#include "KC/KCWardLogic.h"

#if WITH_DEV_AUTOMATION_TESTS

// The ward rules themselves are tested headless in Morpheus/tests (morpheus_tests, morpheus_season). These check
// what the Unreal side adds: axes and units, picking a volume's ward, the visor readout and crowd spots.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCWardAxesTest, "KithCollateral.Ward.UnrealToMorpheusAxes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCWardAxesTest::RunTest(const FString& Parameters)
{
	// +X (forward) is north, +Y (right) is east, centimetres to metres.
	const kc_ward::FMorpheusPoint North = kc_ward::ToMorpheus(100000.0, 0.0, 0.0);
	TestEqual(TEXT("1 km forward is 1 km north"), North.Y, 1000.0);
	TestEqual(TEXT("and no east"), North.X, 0.0);
	const kc_ward::FMorpheusPoint East = kc_ward::ToMorpheus(0.0, 250000.0, 350.0);
	TestEqual(TEXT("2.5 km right is 2.5 km east"), East.X, 2500.0);
	TestEqual(TEXT("height in metres"), East.Z, 3.5);
	double X = 0.0, Y = 0.0, Z = 0.0;
	kc_ward::FromMorpheus(East, X, Y, Z);
	TestEqual(TEXT("round trip X"), X, 0.0);
	TestEqual(TEXT("round trip Y"), Y, 250000.0);
	TestEqual(TEXT("round trip Z"), Z, 350.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCWardVolumeTest, "KithCollateral.Ward.VolumePicksItsWard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCWardVolumeTest::RunTest(const FString& Parameters)
{
	const morpheus::Simulation Sim(7);
	const morpheus::World& W = Sim.GetWorld();
	const morpheus::WardId Busiest = kc_ward::ResolveVolumeWard(W, morpheus::District::Foundation, "");
	TestTrue(TEXT("an unnamed volume gets a populated Foundation ward"),
		Busiest != morpheus::kNone && W.wards[Busiest].populated && W.wards[Busiest].level == morpheus::District::Foundation);
	// Any named ward of the level is taken as given, crowd-only ones included.
	for (const morpheus::Ward& Ward : W.wards)
	{
		if (Ward.level == morpheus::District::Foundation && !Ward.populated)
		{
			TestEqual(TEXT("a named ward is used"), kc_ward::ResolveVolumeWard(W, morpheus::District::Foundation, Ward.code), Ward.id);
			break;
		}
	}
	// A code from another level, or a typo, falls back rather than leaving the greybox empty.
	TestEqual(TEXT("a typo falls back"), kc_ward::ResolveVolumeWard(W, morpheus::District::Foundation, "FND-NOT-A-WARD"), Busiest);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCWardReadoutTest, "KithCollateral.Ward.ScanThenPromote",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCWardReadoutTest::RunTest(const FString& Parameters)
{
	morpheus::Simulation Sim(7);
	const morpheus::WardId Ward = kc_ward::ResolveVolumeWard(Sim.GetWorld(), morpheus::District::Foundation, "");
	const kc_ward::FReadout Before = kc_ward::ReadoutFor(Sim, Ward, 4);
	TestFalse(TEXT("a stranger isn't known"), Before.bKnown);
	TestTrue(TEXT("a stranger scans as a type with no record"), Before.Title.find(", no record") != std::string::npos);
	TestTrue(TEXT("and shows nothing else"), Before.Detail.empty() && Before.Memory.empty());
	TestTrue(TEXT("the same slot is the same person"), kc_ward::ReadoutFor(Sim, Ward, 4).Title == Before.Title);

	const morpheus::PromoteResult Promoted = Sim.Promote(Ward, 4, morpheus::Interaction::Helped);
	TestTrue(TEXT("helping someone promotes them"), Promoted.ok);
	const kc_ward::FReadout After = kc_ward::ReadoutFor(Sim, Ward, 4);
	TestTrue(TEXT("now known"), After.bKnown && After.Persona == Promoted.id);
	TestTrue(TEXT("by name"), After.Title == Sim.GetWorld().personas[Promoted.id].name);
	TestTrue(TEXT("with job and ward"), After.Detail.find(morpheus::ToString(Sim.GetWorld().personas[Promoted.id].job)) == 0);
	TestTrue(TEXT("and what they remember"), After.Memory == "You helped me out once.");
	TestEqual(TEXT("wearing the same coat"), After.Tint, Before.Tint);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCWardSpotsTest, "KithCollateral.Ward.CrowdSpotsAreFixed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCWardSpotsTest::RunTest(const FString& Parameters)
{
	double X1 = 0.0, Y1 = 0.0, X2 = 0.0, Y2 = 0.0;
	kc_ward::SlotSpot("FND-Q0-MINE_WORKS-LOW", 3, 0, 6000.0, 5500.0, X1, Y1);
	kc_ward::SlotSpot("FND-Q0-MINE_WORKS-LOW", 3, 0, 6000.0, 5500.0, X2, Y2);
	TestTrue(TEXT("same ward, slot and try: same spot"), X1 == X2 && Y1 == Y2);
	TestTrue(TEXT("inside the volume"), FMath::Abs(X1) <= 6000.0 && FMath::Abs(Y1) <= 5500.0);
	kc_ward::SlotSpot("FND-Q0-MINE_WORKS-LOW", 3, 1, 6000.0, 5500.0, X2, Y2);
	TestTrue(TEXT("the next try is somewhere else"), X1 != X2 || Y1 != Y2);
	return true;
}

#endif
