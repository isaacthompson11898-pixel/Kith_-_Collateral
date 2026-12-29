// Kith & Collateral - game instance. Owns the player's settings so they outlive any one menu, and applies them to the engine.
#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "KC/UI/KCSettingsModel.h"
#include "KCGameInstance.generated.h"

UCLASS()
class KITHCOLLATERAL_API UKCGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;

	const FKCSettingsValues& GetSettings() const { return Settings; }

	/** Stores new settings and applies them (volume, window mode). */
	void SetSettings(const FKCSettingsValues& In);

private:
	void ApplySettings();

	FKCSettingsValues Settings;
};
