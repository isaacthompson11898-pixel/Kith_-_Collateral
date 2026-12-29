#include "KC/KCPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Components/InputComponent.h"
#include "KC/UI/KCPauseKeys.h"
#include "KC/UI/KCUITheme.h"

AKCPlayerController::AKCPlayerController()
{
	StartMenuClass = UKCStartMenu::StaticClass();
	PauseMenuClass = UKCPauseMenu::StaticClass();
	SettingsScreenClass = UKCSettingsScreen::StaticClass();
}

void AKCPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// The title holds the world still until the player starts a journey.
	SetPause(true);
	StartMenu = CreateWidget<UKCStartMenu>(this, StartMenuClass);
	if (!StartMenu) { return; }

	StartMenu->SetTheme(FKCUIThemeLight());
	StartMenu->SettingsScreenClass = SettingsScreenClass;
	StartMenu->OnContinueRequested.AddUObject(this, &AKCPlayerController::StartPlay);
	StartMenu->OnNewJourneyRequested.AddUObject(this, &AKCPlayerController::StartPlay);
	StartMenu->AddToViewport();

	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(StartMenu->TakeWidget());
	SetInputMode(Mode);
	SetShowMouseCursor(true);
}

void AKCPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	// Pause keys still fire while the world is paused, so the menu can open and close.
	for (const FKey& Key : KCPauseKeys::GetPauseKeys())
	{
		FInputKeyBinding& Binding = InputComponent->BindKey(Key, IE_Pressed, this, &AKCPlayerController::OnPausePressed);
		Binding.bExecuteWhenPaused = true;
	}
}

void AKCPlayerController::StartPlay()
{
	if (!MenuState.RequestStartPlay()) { return; }
	if (StartMenu)
	{
		StartMenu->RemoveFromParent();
		StartMenu = nullptr;
	}
	SetPause(false);
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}

void AKCPlayerController::OnPausePressed()
{
	if (MenuState.Phase == EKCUIMenuPhase::Paused)
	{
		ClosePauseMenu(); // fallback when focus is not on the pause panel; the panel closes itself on the same key
		return;
	}
	if (MenuState.PressPauseKey() == EKCUIKeyResult::OpenPause)
	{
		OpenPauseMenu();
	}
}

void AKCPlayerController::OpenPauseMenu()
{
	PauseMenu = CreateWidget<UKCPauseMenu>(this, PauseMenuClass);
	if (!PauseMenu)
	{
		MenuState.RequestResume();
		return;
	}

	PauseMenu->SetTheme(FKCUIThemeDark());
	PauseMenu->SetDimLayer(FKCUIOverlay()); // blurs and dims the scene behind the panel
	PauseMenu->SettingsScreenClass = SettingsScreenClass;
	PauseMenu->OnResumeRequested.AddUObject(this, &AKCPlayerController::ClosePauseMenu);
	PauseMenu->AddToViewport();
	SetPause(true);

	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(PauseMenu->TakeWidget());
	SetInputMode(Mode);
	SetShowMouseCursor(true);
}

void AKCPlayerController::ClosePauseMenu()
{
	if (!PauseMenu) { return; } // safe to call twice: Resume and the pause key can both get here
	MenuState.RequestResume();
	PauseMenu->RemoveFromParent();
	PauseMenu = nullptr;
	SetPause(false);
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}
