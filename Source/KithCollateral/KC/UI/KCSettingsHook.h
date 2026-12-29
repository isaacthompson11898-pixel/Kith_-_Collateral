// Kith & Collateral - shared Settings hook (M2-TECH-16 d, DEC-0036, DEC-0038). Pause and Start menus each hold one
// TSubclassOf<UUserWidget> SettingsScreenClass; M2-TECH-21 sets it. Null = entry greyed and skipped by navigation.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

namespace KCSettingsHook
{
	/** The Settings entry is selectable only once a screen class is registered. M2-TECH-16 never waits on M2-TECH-21. */
	inline bool IsAvailable(const TSubclassOf<UUserWidget>& SettingsScreenClass)
	{
		return SettingsScreenClass != nullptr;
	}
}
