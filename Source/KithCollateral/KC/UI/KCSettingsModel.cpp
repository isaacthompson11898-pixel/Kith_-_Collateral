#include "KC/UI/KCSettingsModel.h"

TArray<EKCSettingsRow> KCSettingsModel::Rows()
{
	return { EKCSettingsRow::MasterVolume, EKCSettingsRow::Fullscreen, EKCSettingsRow::Back };
}

FKCSettingsValues KCSettingsModel::Adjust(const FKCSettingsValues& In, EKCSettingsRow Row, int32 Step)
{
	FKCSettingsValues Out = In;
	switch (Row)
	{
	case EKCSettingsRow::MasterVolume:
		Out.MasterVolume = FMath::Clamp(In.MasterVolume + Step, 0, MaxVolume);
		break;
	case EKCSettingsRow::Fullscreen:
		if (Step != 0) { Out.bFullscreen = !In.bFullscreen; }
		break;
	case EKCSettingsRow::Back:
		break;
	}
	return Out;
}

float KCSettingsModel::VolumeGain(int32 Volume)
{
	return static_cast<float>(FMath::Clamp(Volume, 0, MaxVolume)) / static_cast<float>(MaxVolume);
}

int32 KCSettingsModel::NextRow(int32 Count, int32 From, int32 Step)
{
	if (Count <= 0 || Step == 0) { return INDEX_NONE; }
	return ((From + (Step > 0 ? 1 : -1)) % Count + Count) % Count;
}
