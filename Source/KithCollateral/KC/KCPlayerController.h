// Kith & Collateral - player controller. Runs the title screen and the pause menu. The project's player controller
// Blueprint is reparented to this class in the editor, so its own setup keeps working.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "KC/UI/KCPauseMenu.h"
#include "KC/UI/KCSettingsScreen.h"
#include "KC/UI/KCStartMenu.h"
#include "KC/UI/KCUIMenuState.h"
#include "KCPlayerController.generated.h"

UCLASS()
class KITHCOLLATERAL_API AKCPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AKCPlayerController();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	const FKCUIMenuState& GetMenuState() const { return MenuState; }

protected:
	/** Screens the menus open. Defaults are the code-built classes; swap in a subclass to restyle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KC|UI")
	TSubclassOf<UKCStartMenu> StartMenuClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KC|UI")
	TSubclassOf<UKCPauseMenu> PauseMenuClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KC|UI")
	TSubclassOf<UKCSettingsScreen> SettingsScreenClass;

private:
	void StartPlay();
	void OpenPauseMenu();
	void ClosePauseMenu();
	void OnPausePressed();

	UPROPERTY(Transient)
	TObjectPtr<UKCStartMenu> StartMenu;

	UPROPERTY(Transient)
	TObjectPtr<UKCPauseMenu> PauseMenu;

	FKCUIMenuState MenuState;
};
