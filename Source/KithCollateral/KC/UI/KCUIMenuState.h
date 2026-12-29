// Kith & Collateral - pure menu state machine. No UObject: the controller owns one and applies it.
#pragma once

#include "CoreMinimal.h"

enum class EKCUIMenuPhase : uint8
{
	Title,
	Playing,
	Paused
};

/** What a key press did to the menu state, so the controller knows which screen to open or close. */
enum class EKCUIKeyResult : uint8
{
	None,
	OpenPause
};

/** Per-row look state of a menu list. */
struct FKCMenuRowState
{
	bool bSelected = false;
	bool bEnabled = true;
};

namespace KCUIMenuRows
{
	/** One state per row: only the row at Selected is selected, and never a disabled one (greyed rows hold no cursor). */
	KITHCOLLATERAL_API TArray<FKCMenuRowState> Resolve(int32 Selected, const TArray<bool>& Enabled);
}

/** Title -> Playing <-> Paused. Each Request* returns true when the phase changed. */
struct KITHCOLLATERAL_API FKCUIMenuState
{
	EKCUIMenuPhase Phase = EKCUIMenuPhase::Title;

	bool RequestStartPlay();
	/** Does nothing on Title (pause key before the game starts). */
	bool RequestPause();
	bool RequestResume();
	/** The pause key: pause when Playing, resume when Paused, nothing on Title. */
	bool RequestTogglePause();

	/** Pause key (Esc, Start, P). Playing -> Paused (OpenPause); else nothing. */
	EKCUIKeyResult PressPauseKey();

	/** Title and Paused block game input; only Playing lets it through. */
	bool BlocksGameInput() const { return Phase != EKCUIMenuPhase::Playing; }
	/** The game clock only advances while Playing. */
	bool IsGameClockRunning() const { return Phase == EKCUIMenuPhase::Playing; }
};
