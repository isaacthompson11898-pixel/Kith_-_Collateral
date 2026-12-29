// Kith & Collateral - start menu pure model. No UObject: entries, focus and the new-journey rule are plain functions,
// so tests need no widget or world.
#pragma once

#include "CoreMinimal.h"

/** What the start menu may read from the save slot without loading it. The save system fills it (or a test injects it). */
struct KITHCOLLATERAL_API FKCUISaveHeader
{
	bool bExists = false;
	int32 Day = 1;
	FName LastHubId; // NAME_None before the first interaction
};

enum class EKCStartEntryId : uint8
{
	Continue,
	NewJourney,
	Settings,
	Credits,
	Quit
};

struct KITHCOLLATERAL_API FKCStartEntry
{
	EKCStartEntryId Id = EKCStartEntryId::Continue;
	FName TextKey;
	bool bVisible = true;
	bool bGreyed = false;

	/** Navigation lands only on shown, non-greyed entries. */
	bool IsFocusable() const { return bVisible && !bGreyed; }
};

namespace KCStartMenuModel
{
	/** All five entries in menu order. Hidden entries stay in the list (bVisible false) so ids are stable. */
	KITHCOLLATERAL_API TArray<FKCStartEntry> BuildEntries(const FKCUISaveHeader& Header, bool bSettingsScreenRegistered, bool bShowSettingsEntry, bool bCreditsScreenRegistered, bool bShowCreditsEntry);

	/** Continue when it shows, otherwise New Journey. INDEX_NONE when nothing is focusable. */
	KITHCOLLATERAL_API int32 InitialFocus(const TArray<FKCStartEntry>& Entries);

	/** Next focusable entry from From in direction Step, wrapping; INDEX_NONE when none. */
	KITHCOLLATERAL_API int32 NextFocusable(const TArray<FKCStartEntry>& Entries, int32 From, int32 Step);

	/** The confirm step shows only when a save exists. */
	KITHCOLLATERAL_API bool NeedsNewJourneyConfirm(const FKCUISaveHeader& Header);

	/** Confirm = start play; Cancel = back to the menu. Neither touches the save. */
	KITHCOLLATERAL_API bool ResolveNewJourney(const FKCUISaveHeader& Header, bool bConfirmed);

	/** Header from a day number (1-based) and the last hub. */
	KITHCOLLATERAL_API FKCUISaveHeader MakeHeader(int32 Day, FName LastHubId);

	/** Continue header from the newest save slot: bFound false = no save, so Continue stays hidden. */
	KITHCOLLATERAL_API FKCUISaveHeader MakeContinueHeader(bool bFound, int32 Day, FName LastHubId);

	/** kc.start.subtitle.dayhub when a hub exists, kc.start.subtitle.day otherwise, NAME_None with no save. */
	KITHCOLLATERAL_API FName SubtitleKey(const FKCUISaveHeader& Header);

	/** Text key of the hub display name: hub.<id>.name. */
	KITHCOLLATERAL_API FName HubNameKey(FName HubId);
}
