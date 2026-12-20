#include "Misc/AutomationTest.h"
#include "KC/KCDayNight.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCDayNightTest, "KithCollateral.DayNight.SunPath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCDayNightTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("sun on the horizon at 6:00"), AKCDayNight::SunPitch(6.f), 0.f, 0.01f);
	TestEqual(TEXT("sun overhead at noon"), AKCDayNight::SunPitch(12.f), -90.f, 0.01f);
	TestEqual(TEXT("sun under the city at midnight"), AKCDayNight::SunPitch(0.f), 90.f, 0.01f);
	TestEqual(TEXT("full day at noon"), AKCDayNight::Daylight(12.f), 1.f, 0.001f);
	TestEqual(TEXT("dark at midnight"), AKCDayNight::Daylight(0.f), 0.f, 0.001f);
	TestTrue(TEXT("dusk is in between"), AKCDayNight::Daylight(18.3f) < 0.5f && AKCDayNight::Daylight(17.f) > 0.5f);
	bool bRisesThenSets = true;
	for (float H = 6.f; H < 11.9f; H += 0.5f)
	{
		bRisesThenSets &= AKCDayNight::Daylight(H + 0.5f) >= AKCDayNight::Daylight(H) && AKCDayNight::Daylight(24.f - H) <= AKCDayNight::Daylight(23.5f - H);
	}
	TestTrue(TEXT("light rises through the morning and falls through the evening"), bRisesThenSets);
	return true;
}

#endif
