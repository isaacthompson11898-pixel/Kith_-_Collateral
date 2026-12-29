// Kith & Collateral - start menu tests: entry list, focus, confirm, subtitle. Pure logic, no world.
#include "Misc/AutomationTest.h"
#include "KC/UI/KCStartMenuModel.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	const FKCStartEntry& Get(const TArray<FKCStartEntry>& E, EKCStartEntryId Id) { return E[static_cast<int32>(Id)]; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStartContinueTest, "KithCollateral.UI.StartContinueVisibility",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FKCStartContinueTest::RunTest(const FString& Parameters)
{
	const TArray<FKCStartEntry> NoSave = KCStartMenuModel::BuildEntries(FKCUISaveHeader(), false, true, false, true);
	TestEqual(TEXT("five entries in order"), NoSave.Num(), 5);
	TestFalse(TEXT("Continue hidden with no save"), Get(NoSave, EKCStartEntryId::Continue).bVisible);
	TestTrue(TEXT("Continue key"), Get(NoSave, EKCStartEntryId::Continue).TextKey == FName(TEXT("menu.start.continue")));
	const TArray<FKCStartEntry> WithSave = KCStartMenuModel::BuildEntries(KCStartMenuModel::MakeHeader(1, NAME_None), false, true, false, true);
	TestTrue(TEXT("Continue shown with a save"), Get(WithSave, EKCStartEntryId::Continue).bVisible);
	TestFalse(TEXT("Continue is not greyed"), Get(WithSave, EKCStartEntryId::Continue).bGreyed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStartNavigationTest, "KithCollateral.UI.StartNavigation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FKCStartNavigationTest::RunTest(const FString& Parameters)
{
	const FKCUISaveHeader Save = KCStartMenuModel::MakeHeader(1, NAME_None);
	// No screens registered: Settings and Credits greyed. Continue -> New Journey -> Quit, wrapping.
	const TArray<FKCStartEntry> Greyed = KCStartMenuModel::BuildEntries(Save, false, true, false, true);
	TestTrue(TEXT("Settings greyed with no screen"), Get(Greyed, EKCStartEntryId::Settings).bGreyed);
	TestTrue(TEXT("Credits greyed with no screen"), Get(Greyed, EKCStartEntryId::Credits).bGreyed);
	TestEqual(TEXT("down from New Journey skips Settings and Credits"), KCStartMenuModel::NextFocusable(Greyed, 1, 1), static_cast<int32>(EKCStartEntryId::Quit));
	TestEqual(TEXT("up from Quit skips Credits and Settings"), KCStartMenuModel::NextFocusable(Greyed, 4, -1), static_cast<int32>(EKCStartEntryId::NewJourney));
	TestEqual(TEXT("down from Quit wraps to Continue"), KCStartMenuModel::NextFocusable(Greyed, 4, 1), static_cast<int32>(EKCStartEntryId::Continue));

	// Both screens registered: Settings and Credits selectable, in order.
	const TArray<FKCStartEntry> Live = KCStartMenuModel::BuildEntries(Save, true, true, true, true);
	TestFalse(TEXT("Settings not greyed once registered"), Get(Live, EKCStartEntryId::Settings).bGreyed);
	TestFalse(TEXT("Credits not greyed once registered"), Get(Live, EKCStartEntryId::Credits).bGreyed);
	TestEqual(TEXT("down from New Journey lands on Settings"), KCStartMenuModel::NextFocusable(Live, 1, 1), static_cast<int32>(EKCStartEntryId::Settings));
	TestEqual(TEXT("down from Settings lands on Credits"), KCStartMenuModel::NextFocusable(Live, 2, 1), static_cast<int32>(EKCStartEntryId::Credits));

	TestEqual(TEXT("no entries gives no focus"), KCStartMenuModel::NextFocusable(TArray<FKCStartEntry>(), 0, 1), static_cast<int32>(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStartFlagsTest, "KithCollateral.UI.StartEntryFlags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FKCStartFlagsTest::RunTest(const FString& Parameters)
{
	const FKCUISaveHeader Save = KCStartMenuModel::MakeHeader(1, NAME_None);
	const TArray<FKCStartEntry> NoSettings = KCStartMenuModel::BuildEntries(Save, true, false, true, true);
	TestFalse(TEXT("bShowSettingsEntry off removes Settings"), Get(NoSettings, EKCStartEntryId::Settings).bVisible);
	TestFalse(TEXT("removed Settings is never focusable"), Get(NoSettings, EKCStartEntryId::Settings).IsFocusable());
	TestEqual(TEXT("down from New Journey goes to Credits"), KCStartMenuModel::NextFocusable(NoSettings, 1, 1), static_cast<int32>(EKCStartEntryId::Credits));
	const TArray<FKCStartEntry> NoCredits = KCStartMenuModel::BuildEntries(Save, true, true, true, false);
	TestFalse(TEXT("bShowCreditsEntry off removes Credits"), Get(NoCredits, EKCStartEntryId::Credits).bVisible);
	TestTrue(TEXT("Settings kept when only Credits is off"), Get(NoCredits, EKCStartEntryId::Settings).bVisible);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStartFocusTest, "KithCollateral.UI.StartInitialFocus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FKCStartFocusTest::RunTest(const FString& Parameters)
{
	const TArray<FKCStartEntry> NoSave = KCStartMenuModel::BuildEntries(FKCUISaveHeader(), false, true, false, true);
	TestEqual(TEXT("focus starts on New Journey with no save"), KCStartMenuModel::InitialFocus(NoSave), static_cast<int32>(EKCStartEntryId::NewJourney));
	const TArray<FKCStartEntry> WithSave = KCStartMenuModel::BuildEntries(KCStartMenuModel::MakeHeader(1, NAME_None), false, true, false, true);
	TestEqual(TEXT("focus starts on Continue with a save"), KCStartMenuModel::InitialFocus(WithSave), static_cast<int32>(EKCStartEntryId::Continue));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStartSubtitleTest, "KithCollateral.UI.StartSubtitle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FKCStartSubtitleTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("day is kept as given"), KCStartMenuModel::MakeHeader(3, NAME_None).Day, 3);
	TestTrue(TEXT("no save, no subtitle"), KCStartMenuModel::SubtitleKey(FKCUISaveHeader()).IsNone());
	TestTrue(TEXT("no hub gives the day-only key"),
		KCStartMenuModel::SubtitleKey(KCStartMenuModel::MakeHeader(3, NAME_None)) == FName(TEXT("kc.start.subtitle.day")));
	TestTrue(TEXT("a hub gives the day-and-hub key"),
		KCStartMenuModel::SubtitleKey(KCStartMenuModel::MakeHeader(3, TEXT("harbour"))) == FName(TEXT("kc.start.subtitle.dayhub")));
	TestTrue(TEXT("hub name key"), KCStartMenuModel::HubNameKey(TEXT("harbour")) == FName(TEXT("hub.harbour.name")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStartNewJourneyTest, "KithCollateral.UI.StartNewJourneyConfirm",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FKCStartNewJourneyTest::RunTest(const FString& Parameters)
{
	const FKCUISaveHeader None;
	const FKCUISaveHeader Save = KCStartMenuModel::MakeHeader(1, NAME_None);
	TestFalse(TEXT("no confirm without a save"), KCStartMenuModel::NeedsNewJourneyConfirm(None));
	TestTrue(TEXT("no save starts at once"), KCStartMenuModel::ResolveNewJourney(None, false));
	TestTrue(TEXT("confirm shows with a save"), KCStartMenuModel::NeedsNewJourneyConfirm(Save));
	TestFalse(TEXT("Cancel does not start play"), KCStartMenuModel::ResolveNewJourney(Save, false));
	TestTrue(TEXT("Confirm starts play"), KCStartMenuModel::ResolveNewJourney(Save, true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCStartContinueSlotsTest, "KithCollateral.UI.StartContinueMostRecent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FKCStartContinueSlotsTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("no save: no Continue header"), KCStartMenuModel::MakeContinueHeader(false, 1, NAME_None).bExists);
	const FKCUISaveHeader H = KCStartMenuModel::MakeContinueHeader(true, 3, TEXT("harbour"));
	TestTrue(TEXT("a save: Continue shows"), H.bExists);
	TestEqual(TEXT("subtitle day from that save"), H.Day, 3);
	TestTrue(TEXT("subtitle hub from that save"), H.LastHubId == FName(TEXT("harbour")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
