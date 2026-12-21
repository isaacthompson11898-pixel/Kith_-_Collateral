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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCTrafficSkywayTest, "KithCollateral.Traffic.Skyway",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCTrafficSkywayTest::RunTest(const FString& Parameters)
{
	const float Spacing = 100000.f, Height = 10000.f, Lane = 1500.f;
	TArray<FVector> Loop;
	AKCTrafficDirector::SkywayLoop(2, -1, 2, 1, Spacing, Height, Lane, 25000.f, Loop);
	TestTrue(TEXT("waypoints down every street"), Loop.Num() >= 12);
	int32 OffLane = 0, WrongSide = 0, Long = 0;
	for (int32 i = 0; i < Loop.Num(); ++i)
	{
		const FVector& A = Loop[i];
		const FVector& B = Loop[(i + 1) % Loop.Num()];
		// In a lane: Lane away from a main street's centre line, at the lane height.
		const float OffX = FMath::Abs(A.X - FMath::RoundToFloat(A.X / Spacing) * Spacing);
		const float OffY = FMath::Abs(A.Y - FMath::RoundToFloat(A.Y / Spacing) * Spacing);
		OffLane += !(FMath::IsNearlyEqual(OffX, Lane, 1.f) || FMath::IsNearlyEqual(OffY, Lane, 1.f)) || !FMath::IsNearlyEqual(A.Z, Height, 0.1f);
		// Right-hand traffic: the street's centre line is on the left of travel (Y right of X, so left = -right).
		const FVector2D Dir = FVector2D(B - A).GetSafeNormal();
		const FVector2D Left(Dir.Y, -Dir.X);
		const FVector2D Mid = FVector2D(A + B) * 0.5f;
		const FVector2D Centre(FMath::RoundToFloat(Mid.X / Spacing) * Spacing, FMath::RoundToFloat(Mid.Y / Spacing) * Spacing);
		const float Across = FMath::Abs(Dir.X) > 0.5f ? Centre.Y - Mid.Y : Centre.X - Mid.X;
		const float LeftAcross = FMath::Abs(Dir.X) > 0.5f ? Left.Y : Left.X;
		WrongSide += Across * LeftAcross <= 0.f;
		Long += FVector::Dist(A, B) > 25000.f + 1.f + 2.f * Lane;
	}
	TestEqual(TEXT("every waypoint is in a lane at the lane height"), OffLane, 0);
	TestEqual(TEXT("right-hand traffic: the centre line is on the left"), WrongSide, 0);
	TestEqual(TEXT("legs stay short, so the curve keeps to the street"), Long, 0);
	return true;
}

#endif
