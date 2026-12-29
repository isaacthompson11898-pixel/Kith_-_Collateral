#include "KC/UI/KCUIMenuState.h"

bool FKCUIMenuState::RequestStartPlay()
{
	if (Phase != EKCUIMenuPhase::Title) { return false; }
	Phase = EKCUIMenuPhase::Playing;
	return true;
}

bool FKCUIMenuState::RequestPause()
{
	if (Phase != EKCUIMenuPhase::Playing) { return false; }
	Phase = EKCUIMenuPhase::Paused;
	return true;
}

bool FKCUIMenuState::RequestResume()
{
	if (Phase != EKCUIMenuPhase::Paused) { return false; }
	Phase = EKCUIMenuPhase::Playing;
	return true;
}

bool FKCUIMenuState::RequestTogglePause()
{
	return Phase == EKCUIMenuPhase::Paused ? RequestResume() : RequestPause();
}

EKCUIKeyResult FKCUIMenuState::PressPauseKey()
{
	return RequestPause() ? EKCUIKeyResult::OpenPause : EKCUIKeyResult::None;
}

TArray<FKCMenuRowState> KCUIMenuRows::Resolve(int32 Selected, const TArray<bool>& Enabled)
{
	TArray<FKCMenuRowState> Out;
	for (int32 i = 0; i < Enabled.Num(); ++i)
	{
		Out.Add({ i == Selected && Enabled[i], Enabled[i] });
	}
	return Out;
}
