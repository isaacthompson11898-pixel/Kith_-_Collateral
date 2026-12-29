#include "KC/UI/KCPauseKeys.h"

TArray<FKey> KCPauseKeys::GetPauseKeys()
{
	return { EKeys::Escape, EKeys::Gamepad_Special_Right, EKeys::P };
}

bool KCPauseKeys::IsPauseKey(const FKey& Key)
{
	return GetPauseKeys().Contains(Key);
}

bool KCPauseKeys::HasDuplicateKey(const TArray<FKey>& Keys, FKey* OutDuplicate)
{
	for (int32 i = 0; i < Keys.Num(); ++i)
	{
		for (int32 j = i + 1; j < Keys.Num(); ++j)
		{
			if (Keys[i] == Keys[j])
			{
				if (OutDuplicate) { *OutDuplicate = Keys[i]; }
				return true;
			}
		}
	}
	return false;
}
