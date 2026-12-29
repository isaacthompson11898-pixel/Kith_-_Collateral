#include "KC/UI/KCStartMenuModel.h"

TArray<FKCStartEntry> KCStartMenuModel::BuildEntries(const FKCUISaveHeader& Header, bool bSettingsScreenRegistered, bool bShowSettingsEntry, bool bCreditsScreenRegistered, bool bShowCreditsEntry)
{
	// Raw text keys only: the words live in the UI text table.
	return {
		// Continue is hidden, not greyed, with no save.
		{ EKCStartEntryId::Continue,   TEXT("menu.start.continue"),   Header.bExists, false },
		{ EKCStartEntryId::NewJourney, TEXT("menu.start.newjourney"), true, false },
		// Greyed until a screen is registered; the flag removes it entirely.
		{ EKCStartEntryId::Settings,   TEXT("menu.start.settings"),   bShowSettingsEntry, !bSettingsScreenRegistered },
		{ EKCStartEntryId::Credits,    TEXT("menu.start.credits"),    bShowCreditsEntry, !bCreditsScreenRegistered },
		{ EKCStartEntryId::Quit,       TEXT("menu.start.quit"),       true, false },
	};
}

int32 KCStartMenuModel::NextFocusable(const TArray<FKCStartEntry>& Entries, int32 From, int32 Step)
{
	const int32 Num = Entries.Num();
	if (Num == 0 || Step == 0) { return INDEX_NONE; }
	const int32 Dir = Step > 0 ? 1 : -1;
	for (int32 n = 1; n <= Num; ++n)
	{
		const int32 i = ((From + Dir * n) % Num + Num) % Num;
		if (Entries[i].IsFocusable()) { return i; }
	}
	return INDEX_NONE;
}

int32 KCStartMenuModel::InitialFocus(const TArray<FKCStartEntry>& Entries)
{
	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		if (Entries[i].IsFocusable()) { return i; } // Continue is first and only focusable when shown
	}
	return INDEX_NONE;
}

bool KCStartMenuModel::NeedsNewJourneyConfirm(const FKCUISaveHeader& Header)
{
	return Header.bExists;
}

bool KCStartMenuModel::ResolveNewJourney(const FKCUISaveHeader& Header, bool bConfirmed)
{
	// The save is never deleted here: it is overwritten only on the next save.
	return !NeedsNewJourneyConfirm(Header) || bConfirmed;
}

FKCUISaveHeader KCStartMenuModel::MakeHeader(int32 Day, FName LastHubId)
{
	FKCUISaveHeader H;
	H.bExists = true;
	H.Day = Day;
	H.LastHubId = LastHubId;
	return H;
}

FKCUISaveHeader KCStartMenuModel::MakeContinueHeader(bool bFound, int32 Day, FName LastHubId)
{
	return bFound ? MakeHeader(Day, LastHubId) : FKCUISaveHeader();
}

FName KCStartMenuModel::SubtitleKey(const FKCUISaveHeader& Header)
{
	if (!Header.bExists) { return NAME_None; }
	return Header.LastHubId.IsNone() ? FName(TEXT("kc.start.subtitle.day")) : FName(TEXT("kc.start.subtitle.dayhub"));
}

FName KCStartMenuModel::HubNameKey(FName HubId)
{
	return FName(*FString::Printf(TEXT("hub.%s.name"), *HubId.ToString()));
}
