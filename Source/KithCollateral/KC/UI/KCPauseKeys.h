// Kith & Collateral - pause key list (M2-TECH-16 d, DEC-0031). Pure: no controller, no world.
#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

namespace KCPauseKeys
{
	/** IA_Pause keys: Escape, gamepad Start (Special Right), P. P is the PIE-safe alternate (Esc ends a PIE session). DEC-0031. */
	KITHCOLLATERAL_API TArray<FKey> GetPauseKeys();

	/** True when Key is one of the pause keys (the open Pause menu uses it to close on the same key). */
	KITHCOLLATERAL_API bool IsPauseKey(const FKey& Key);

	/** "Bound twice in this context" check over a supplied key list; OutDuplicate gets the first repeated key. */
	KITHCOLLATERAL_API bool HasDuplicateKey(const TArray<FKey>& Keys, FKey* OutDuplicate = nullptr);
}
