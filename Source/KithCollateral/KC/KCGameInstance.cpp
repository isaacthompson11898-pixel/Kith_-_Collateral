#include "KC/KCGameInstance.h"

#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/App.h"

void UKCGameInstance::Init()
{
	Super::Init();
	// Read the window mode the player already has. Applying here would change the window before anyone asked.
	if (GEngine && GEngine->GetGameUserSettings())
	{
		Settings.bFullscreen = GEngine->GetGameUserSettings()->GetFullscreenMode() == EWindowMode::Fullscreen;
	}
}

void UKCGameInstance::SetSettings(const FKCSettingsValues& In)
{
	Settings = In;
	ApplySettings();
}

void UKCGameInstance::ApplySettings()
{
	FApp::SetVolumeMultiplier(KCSettingsModel::VolumeGain(Settings.MasterVolume));
	if (UGameUserSettings* User = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		User->SetFullscreenMode(Settings.bFullscreen ? EWindowMode::Fullscreen : EWindowMode::Windowed);
		User->ApplySettings(false);
	}
}
