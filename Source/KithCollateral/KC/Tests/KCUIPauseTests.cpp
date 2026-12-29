// Kith & Collateral - M2-TECH-16 Pause tests: entry list, Settings hook, key list. Pure logic, no world.
#include "Misc/AutomationTest.h"
#include "KC/UI/KCPauseKeys.h"
#include "KC/UI/KCPauseMenu.h"
#include "KC/UI/KCSettingsHook.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCPauseEntriesTest, "KithCollateral.UI.PauseEntryList",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FKCPauseEntriesTest::RunTest(const FString& Parameters)
{
	const TArray<FKCPauseEntry> E = UKCPauseMenu::BuildEntries(false, false);
	TestEqual(TEXT("four entries"), E.Num(), 4);
	TestTrue(TEXT("order Resume, SaveLoad, Settings, Quit"),
		E[0].Id == EKCPauseEntryId::Resume && E[1].Id == EKCPauseEntryId::SaveLoad
		&& E[2].Id == EKCPauseEntryId::Settings && E[3].Id == EKCPauseEntryId::Quit);
	TestTrue(TEXT("Resume key"), E[0].TextKey == FName(TEXT("menu.pause.resume")));
	TestTrue(TEXT("Settings key"), E[2].TextKey == FName(TEXT("menu.pause.settings")));
	TestTrue(TEXT("Resume enabled"), E[0].bEnabled);
	TestTrue(TEXT("Quit enabled"), E[3].bEnabled);
	TestFalse(TEXT("Save / Load disabled with no menu class"), E[1].bEnabled);
	const TArray<FKCPauseEntry> WithMenu = UKCPauseMenu::BuildEntries(true, false);
	TestTrue(TEXT("Save / Load enabled once a menu exists"), WithMenu[1].bEnabled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCPauseSettingsHookTest, "KithCollateral.UI.PauseSettingsHook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FKCPauseSettingsHookTest::RunTest(const FString& Parameters)
{
	TSubclassOf<UUserWidget> None;
	TestFalse(TEXT("hook unavailable with no screen"), KCSettingsHook::IsAvailable(None));
	const TArray<FKCPauseEntry> Greyed = UKCPauseMenu::BuildEntries(false, KCSettingsHook::IsAvailable(None));
	TestFalse(TEXT("Settings greyed with no screen"), Greyed[2].bEnabled);
	// Save / Load and Settings are both disabled here: down from Resume lands on Quit, and up from Resume wraps to Quit.
	TestEqual(TEXT("down from Resume skips greyed entries"), UKCPauseMenu::NextFocusable(Greyed, 0, 1), 3);
	TestEqual(TEXT("up from Resume wraps to Quit"), UKCPauseMenu::NextFocusable(Greyed, 0, -1), 3);

	TSubclassOf<UUserWidget> Some = UUserWidget::StaticClass(); // any non-null class stands in for the screen
	TestTrue(TEXT("hook available with a screen"), KCSettingsHook::IsAvailable(Some));
	const TArray<FKCPauseEntry> Live = UKCPauseMenu::BuildEntries(false, KCSettingsHook::IsAvailable(Some));
	TestTrue(TEXT("Settings selectable with a screen"), Live[2].bEnabled);
	TestEqual(TEXT("down from Resume lands on Settings"), UKCPauseMenu::NextFocusable(Live, 0, 1), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCPauseKeysTest, "KithCollateral.UI.PauseKeys",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FKCPauseKeysTest::RunTest(const FString& Parameters)
{
	const TArray<FKey> Keys = KCPauseKeys::GetPauseKeys();
	TestEqual(TEXT("three pause keys"), Keys.Num(), 3);
	TestTrue(TEXT("Escape"), Keys.Contains(EKeys::Escape));
	TestTrue(TEXT("Gamepad Start (Special Right)"), Keys.Contains(EKeys::Gamepad_Special_Right));
	TestTrue(TEXT("P"), Keys.Contains(EKeys::P));
	TestFalse(TEXT("own list has no duplicate"), KCPauseKeys::HasDuplicateKey(Keys));
	TestFalse(TEXT("F is not a pause key (mount stays F)"), KCPauseKeys::IsPauseKey(EKeys::F));

	FKey Dup;
	const TArray<FKey> Clash = { EKeys::Escape, EKeys::P, EKeys::Escape };
	TestTrue(TEXT("duplicate found"), KCPauseKeys::HasDuplicateKey(Clash, &Dup));
	TestTrue(TEXT("duplicate is Escape"), Dup == EKeys::Escape);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
