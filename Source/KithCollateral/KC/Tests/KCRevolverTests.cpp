#include "Misc/AutomationTest.h"
#include "KC/KCRevolverComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCMagazineTest, "KithCollateral.Weapon.Magazine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCMagazineTest::RunTest(const FString& Parameters)
{
	FKCMagazine Mag;
	TestTrue(TEXT("starts full"), Mag.IsFull());
	for (int32 i = 0; i < 6; ++i)
	{
		TestTrue(TEXT("round fires"), Mag.TryConsume());
	}
	TestFalse(TEXT("empty cylinder does not fire"), Mag.TryConsume());
	TestEqual(TEXT("never below zero"), Mag.Rounds, 0);
	Mag.Refill();
	TestEqual(TEXT("reload refills to capacity"), Mag.Rounds, Mag.Capacity);
	return true;
}

#endif
