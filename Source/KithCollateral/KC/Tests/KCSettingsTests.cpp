// Kith & Collateral - Settings model tests: rows, volume clamp, fullscreen toggle, gain, row wrap. Pure logic, no world.
#include "Misc/AutomationTest.h"
#include "KC/UI/KCSettingsModel.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCSettingsRowsTest, "KithCollateral.UI.SettingsRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FKCSettingsRowsTest::RunTest(const FString& Parameters)
{
	const TArray<EKCSettingsRow> Rows = KCSettingsModel::Rows();
	TestEqual(TEXT("three rows"), Rows.Num(), 3);
	TestTrue(TEXT("order: volume, fullscreen, back"),
		Rows[0] == EKCSettingsRow::MasterVolume && Rows[1] == EKCSettingsRow::Fullscreen && Rows[2] == EKCSettingsRow::Back);
	TestEqual(TEXT("down from back wraps to volume"), KCSettingsModel::NextRow(3, 2, 1), 0);
	TestEqual(TEXT("up from volume wraps to back"), KCSettingsModel::NextRow(3, 0, -1), 2);
	TestEqual(TEXT("no rows gives no focus"), KCSettingsModel::NextRow(0, 0, 1), static_cast<int32>(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCSettingsVolumeTest, "KithCollateral.UI.SettingsVolume",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FKCSettingsVolumeTest::RunTest(const FString& Parameters)
{
	FKCSettingsValues V;
	V.MasterVolume = 5;
	TestEqual(TEXT("step up"), KCSettingsModel::Adjust(V, EKCSettingsRow::MasterVolume, 1).MasterVolume, 6);
	TestEqual(TEXT("step down"), KCSettingsModel::Adjust(V, EKCSettingsRow::MasterVolume, -1).MasterVolume, 4);

	V.MasterVolume = KCSettingsModel::MaxVolume;
	TestEqual(TEXT("clamps at max"), KCSettingsModel::Adjust(V, EKCSettingsRow::MasterVolume, 1).MasterVolume, KCSettingsModel::MaxVolume);
	V.MasterVolume = 0;
	TestEqual(TEXT("clamps at zero"), KCSettingsModel::Adjust(V, EKCSettingsRow::MasterVolume, -1).MasterVolume, 0);

	TestEqual(TEXT("gain at zero"), KCSettingsModel::VolumeGain(0), 0.f);
	TestEqual(TEXT("gain at max"), KCSettingsModel::VolumeGain(KCSettingsModel::MaxVolume), 1.f);
	TestEqual(TEXT("gain at half"), KCSettingsModel::VolumeGain(KCSettingsModel::MaxVolume / 2), 0.5f);
	TestEqual(TEXT("gain clamps above max"), KCSettingsModel::VolumeGain(99), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCSettingsFullscreenTest, "KithCollateral.UI.SettingsFullscreen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FKCSettingsFullscreenTest::RunTest(const FString& Parameters)
{
	FKCSettingsValues V;
	V.bFullscreen = true;
	TestFalse(TEXT("toggles off"), KCSettingsModel::Adjust(V, EKCSettingsRow::Fullscreen, 1).bFullscreen);
	TestTrue(TEXT("toggle leaves volume alone"), KCSettingsModel::Adjust(V, EKCSettingsRow::Fullscreen, 1).MasterVolume == V.MasterVolume);
	TestTrue(TEXT("back changes nothing"), KCSettingsModel::Adjust(V, EKCSettingsRow::Back, 1).bFullscreen);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
