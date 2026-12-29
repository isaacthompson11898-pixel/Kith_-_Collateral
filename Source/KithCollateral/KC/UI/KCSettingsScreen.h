// Kith & Collateral - Settings screen (bare minimum). Holds no audio or window rule: it edits FKCSettingsValues and
// raises OnSettingsChanged; the controller applies them. Up/Down move, Left/Right change, Escape or Back closes.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "KC/UI/KCCodeWidget.h"
#include "KC/UI/KCSettingsModel.h"
#include "KCSettingsScreen.generated.h"

class UButton;
class UTextBlock;
class UWidget;

DECLARE_MULTICAST_DELEGATE_OneParam(FKCSettingsChangedDelegate, const FKCSettingsValues&);

UCLASS()
class KITHCOLLATERAL_API UKCSettingsScreen : public UKCCodeWidget
{
	GENERATED_BODY()

public:
	/** UI text table: key -> text. Missing keys show the key itself. */
	UPROPERTY(BlueprintReadWrite, Category = "KC|UI")
	TSoftObjectPtr<UDataTable> TextTable;

	/** Values shown when the screen opens. Set before AddToViewport. */
	FKCSettingsValues Values;

	/** Fired after every change, with the new values. */
	FKCSettingsChangedDelegate OnSettingsChanged;

protected:
	virtual UWidget* BuildRoot() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	UFUNCTION() void HandleFullscreenClicked();
	UFUNCTION() void HandleBackClicked();

	void SetFocusIndex(int32 NewIndex);
	void RefreshRows();
	void ApplyRow(EKCSettingsRow Row, int32 Step);
	FText ValueText(EKCSettingsRow Row) const;

	TArray<EKCSettingsRow> RowIds;
	int32 FocusIndex = INDEX_NONE;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> Buttons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ValueTexts;
};
