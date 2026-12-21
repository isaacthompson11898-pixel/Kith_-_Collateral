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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCShipThrottleTest, "KithCollateral.Ship.Throttle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCShipThrottleTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("scroll up 10%"), AKCShipPawn::StepThrottle(1.f, 1.f, 0.1f, 3.f), 1.1f);
	TestEqual(TEXT("big wheel delta is still one notch"), AKCShipPawn::StepThrottle(1.f, 120.f, 0.1f, 3.f), 1.1f);
	TestEqual(TEXT("never below base"), AKCShipPawn::StepThrottle(1.f, -1.f, 0.1f, 3.f), 1.f);
	TestEqual(TEXT("caps at 3x"), AKCShipPawn::StepThrottle(2.95f, 1.f, 0.1f, 3.f), 3.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCBoostTankTest, "KithCollateral.Ship.BoostTank",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCBoostTankTest::RunTest(const FString& Parameters)
{
	FKCBoostTank Tank;
	const float Dt = 0.1f;
	int32 BoostFrames = 0;
	for (int32 i = 0; i < 50; ++i) // hold boost for 5 s
	{
		BoostFrames += Tank.Update(true, Dt) ? 1 : 0;
	}
	TestTrue(TEXT("boost lasts ~3 s"), BoostFrames >= 30 && BoostFrames <= 31); // float rounding may add a frame
	TestTrue(TEXT("empty tank locks out"), Tank.bLockedOut);
	TestTrue(TEXT("locked tank does not boost"), !Tank.Update(true, Dt));

	FKCBoostTank Refill;
	Refill.Charge = 0.f;
	Refill.bLockedOut = true;
	for (int32 i = 0; i < 29; ++i)
	{
		Refill.Update(false, Dt);
	}
	TestTrue(TEXT("still locked just before full"), Refill.bLockedOut);
	Refill.Update(false, Dt);
	Refill.Update(false, Dt);
	TestFalse(TEXT("unlocked once refilled in 3 s"), Refill.bLockedOut);
	TestTrue(TEXT("boost works again"), Refill.Update(true, Dt));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCJetpackTest, "KithCollateral.Maneuver.Jetpack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCJetpackTest::RunTest(const FString& Parameters)
{
	// From a fall, thrust turns the character upward within about a second and never overshoots the climb speed.
	float Z = -2000.f;
	float TimeToClimb = -1.f;
	for (int32 Frame = 0; Frame < 120; ++Frame)
	{
		Z = UKCManeuverComponent::StepJetpackZ(Z, 1200.f, 4000.f, 1.f / 60.f) - 1715.f / 60.f;	// gravity pulls each frame
		if (TimeToClimb < 0.f && Z > 0.f)
		{
			TimeToClimb = Frame / 60.f;
		}
		TestTrue(TEXT("never faster than the climb speed"), Z <= 1200.f + 1.f);
	}
	TestTrue(TEXT("climbs out of a fall within a second"), TimeToClimb >= 0.f && TimeToClimb < 1.f);
	TestTrue(TEXT("holds a steady climb against gravity"), Z > 1000.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCJetBoostTest, "KithCollateral.Maneuver.JetBoost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCJetBoostTest::RunTest(const FString& Parameters)
{
	// From a slow fall, boosting while looking 20 degrees up and to the side reaches jet speed along the view in ~1 s.
	const FVector Aim = FRotator(20.f, 45.f, 0.f).Vector();
	FVector V(0.f, 0.f, -1000.f);
	float TimeToSpeed = -1.f;
	for (int32 Frame = 0; Frame < 120; ++Frame)
	{
		V = UKCManeuverComponent::StepJetBoost(V, Aim, 4500.f, 6000.f, 1.f / 60.f);
		TestTrue(TEXT("never faster than jet speed"), V.Size() <= 4500.f + 1.f);
		if (TimeToSpeed < 0.f && V.Size() > 4400.f)
		{
			TimeToSpeed = Frame / 60.f;
		}
	}
	TestTrue(TEXT("reaches jet speed within about a second"), TimeToSpeed >= 0.f && TimeToSpeed < 1.2f);
	TestTrue(TEXT("flies where the camera looks"), FVector::DotProduct(V.GetSafeNormal(), Aim) > 0.999f);
	TestTrue(TEXT("climbs when looking up"), V.Z > 1000.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCFlightLeanTest, "KithCollateral.Maneuver.FlightLean",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCFlightLeanTest::RunTest(const FString& Parameters)
{
	const FVector2D Hover = UKCManeuverComponent::FlightLean(0.f, 0.f, 4500.f, 85.f, 35.f);
	const FVector2D Cruise = UKCManeuverComponent::FlightLean(2000.f, 0.f, 4500.f, 85.f, 35.f);
	const FVector2D Boost = UKCManeuverComponent::FlightLean(4500.f, 0.f, 4500.f, 85.f, 35.f);
	TestTrue(TEXT("upright when hovering"), Hover.IsNearlyZero());
	TestTrue(TEXT("leans into a cruise like a flying car"), Cruise.X > 25.f && Cruise.X < 50.f);
	TestTrue(TEXT("nearly flat at boost speed, Iron Man style"), FMath::IsNearlyEqual(Boost.X, 85.0, 0.01));
	TestTrue(TEXT("never past the lean limit"), FMath::IsNearlyEqual(UKCManeuverComponent::FlightLean(9000.f, 0.f, 4500.f, 85.f, 35.f).X, 85.0, 0.01));
	TestTrue(TEXT("banks right into a right turn"), UKCManeuverComponent::FlightLean(2000.f, 60.f, 4500.f, 85.f, 35.f).Y > 0.f);
	TestTrue(TEXT("bank limited"), FMath::IsNearlyEqual(UKCManeuverComponent::FlightLean(2000.f, -1000.f, 4500.f, 85.f, 35.f).Y, -35.0, 0.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCSkydiveTest, "KithCollateral.Maneuver.Skydive",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCSkydiveTest::RunTest(const FString& Parameters)
{
	const FVector Forward(1.f, 0.f, 0.f);
	// Belly down: the fall is capped at terminal speed, sideways drift is left to air control.
	const FVector Belly = UKCManeuverComponent::StepSkydive(FVector(300.f, 0.f, -7000.f), Forward, false, 5000.f, 8000.f, 2500.f, 1500.f, 1.f / 60.f);
	TestTrue(TEXT("belly-down falls no faster than terminal"), FMath::IsNearlyEqual(Belly.Z, -5000.0, 1.0));
	TestTrue(TEXT("belly-down keeps its drift"), FMath::IsNearlyEqual(Belly.X, 300.0, 1.0));
	// Head dive: falls faster and builds a forward glide over a few seconds.
	FVector Dive(0.f, 0.f, -5000.f);
	for (int32 Frame = 0; Frame < 180; ++Frame)
	{
		Dive = UKCManeuverComponent::StepSkydive(Dive + FVector(0.f, 0.f, -1715.f / 60.f), Forward, true, 5000.f, 8000.f, 2500.f, 1500.f, 1.f / 60.f);
	}
	TestTrue(TEXT("diving falls faster than belly-down"), Dive.Z < -5000.f && Dive.Z >= -8000.f);
	TestTrue(TEXT("diving glides forward"), FMath::IsNearlyEqual(Dive.X, 2500.0, 1.0) && FMath::IsNearlyZero(Dive.Y, 1.0));
	return true;
}

#endif
