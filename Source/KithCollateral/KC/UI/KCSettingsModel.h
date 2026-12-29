// Kith & Collateral - Settings model. The bare minimum (master volume, fullscreen). Pure rules, no widget.
#pragma once

#include "CoreMinimal.h"

/** The values the Settings screen edits. Plain data: the controller reads them and applies them to audio and window mode. */
struct KITHCOLLATERAL_API FKCSettingsValues
{
	/** 0..KCSettingsModel::MaxVolume. */
	int32 MasterVolume = 10;
	bool bFullscreen = true;
};

/** One row of the Settings screen. Add a row here, in KCSettingsModel::Rows and in the screen's switch. */
enum class EKCSettingsRow : uint8
{
	MasterVolume,
	Fullscreen,
	Back
};

namespace KCSettingsModel
{
	inline constexpr int32 MaxVolume = 10;

	/** Rows in menu order. */
	KITHCOLLATERAL_API TArray<EKCSettingsRow> Rows();

	/** Applies one step to a row. Volume moves by Step and clamps to 0..MaxVolume. Fullscreen flips on any non-zero step. Back changes nothing. */
	KITHCOLLATERAL_API FKCSettingsValues Adjust(const FKCSettingsValues& In, EKCSettingsRow Row, int32 Step);

	/** Volume as a 0..1 gain for the audio mix. */
	KITHCOLLATERAL_API float VolumeGain(int32 Volume);

	/** Next row index from From in direction Step (+1 / -1), wrapping. */
	KITHCOLLATERAL_API int32 NextRow(int32 Count, int32 From, int32 Step);
}
