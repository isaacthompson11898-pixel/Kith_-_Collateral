#include "Misc/AutomationTest.h"
#include "KC/KCManeuverComponent.h"
#include "KC/KCShipPawn.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCWalkSpeedTest, "KithCollateral.Maneuver.WalkSpeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCWalkSpeedTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("walk"), UKCManeuverComponent::ComputeWalkSpeed(500.f, false, false, 1.75f, 0.45f), 500.f);
	TestEqual(TEXT("sprint"), UKCManeuverComponent::ComputeWalkSpeed(500.f, true, false, 1.75f, 0.45f), 875.f);
	TestEqual(TEXT("aim"), UKCManeuverComponent::ComputeWalkSpeed(500.f, false, true, 1.75f, 0.45f), 225.f);
	TestEqual(TEXT("aim beats sprint"), UKCManeuverComponent::ComputeWalkSpeed(500.f, true, true, 1.75f, 0.45f), 225.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCShipFlightTest, "KithCollateral.Ship.StepVelocity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCShipFlightTest::RunTest(const FString& Parameters)
{
	// Full thrust for 10 s never exceeds the cap.
	FVector V = FVector::ZeroVector;
	for (int32 i = 0; i < 600; ++i)
	{
		V = AKCShipPawn::StepVelocity(V, FVector(4000.f, 0.f, 0.f), 1.2f, 6000.f, 1.f / 60.f);
	}
	TestTrue(TEXT("speed capped"), V.Size() <= 6000.f + KINDA_SMALL_NUMBER);
	TestTrue(TEXT("moving forward"), V.X > 1000.f);

	// Releasing thrust coasts down.
	const FVector Coast = AKCShipPawn::StepVelocity(V, FVector::ZeroVector, 1.2f, 6000.f, 1.f);
	TestTrue(TEXT("drag slows the ship"), Coast.Size() < V.Size());
	TestTrue(TEXT("drag keeps direction"), Coast.X > 0.f);
	return true;
}

#endif
