#include "Misc/AutomationTest.h"
#include "KC/KCTrafficDirector.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCTrafficLoopTest, "KithCollateral.Traffic.Loop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCTrafficLoopTest::RunTest(const FString& Parameters)
{
	const TArray<FVector> Square = { FVector(0, 0, 0), FVector(1000, 0, 0), FVector(1000, 1000, 0), FVector(0, 1000, 0) };
	// Passes through each waypoint at the start of its segment.
	for (int32 i = 0; i < Square.Num(); ++i)
	{
		TestTrue(FString::Printf(TEXT("hits waypoint %d"), i), AKCTrafficDirector::EvaluateLoop(Square, i, 0.f).Equals(Square[i], 0.1f));
	}
	// The loop closes: the end of the last segment is the first waypoint.
	TestTrue(TEXT("loop closes"), AKCTrafficDirector::EvaluateLoop(Square, 3, 1.f).Equals(Square[0], 0.1f));
	// Continuous between segments.
	TestTrue(TEXT("continuous"), AKCTrafficDirector::EvaluateLoop(Square, 0, 1.f).Equals(AKCTrafficDirector::EvaluateLoop(Square, 1, 0.f), 0.1f));
	return true;
}

#endif
