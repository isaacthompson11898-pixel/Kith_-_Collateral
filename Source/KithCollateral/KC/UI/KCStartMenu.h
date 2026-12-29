// Kith & Collateral - start menu (code-built). Holds no game rule: it shows the model's entries and raises delegates;
// the controller loads, starts and unpauses. Set SetTheme(Light) before AddToViewport.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "KC/UI/KCCodeWidget.h"
#include "KC/UI/KCStartMenuModel.h"
#include "KCStartMenu.generated.h"

class UBorder;
class UButton;
class UTextBlock;
class UWidget;

/** Start menu layout. Every number is a tuning field, not a literal in the widget. */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCUIStartMenuConfig
{
	GENERATED_BODY()

	/** Top-left of the title, in viewport fractions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Start")
	FVector2D TitlePosition = FVector2D(0.08f, 0.08f);

	/** Top-left of the key hint, in viewport fractions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Start")
	FVector2D HintPosition = FVector2D(0.08f, 0.92f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Start")
	float TitleUnderlineThickness = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Start")
	float KeyChipOutlineWidth = 2.f;

	/** Inner padding of an entry row and of the key chip. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Start")
	float EntryPadding = 8.f;

	/** Removes the entry entirely when false. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Start")
	bool bShowSettingsEntry = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Start")
	bool bShowCreditsEntry = true;

	/** Blur of the scene behind the title. Only the backdrop is blurred; the text and icons stay sharp. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Start", meta = (ClampMin = "0.0"))
	float BackgroundBlurStrength = 12.f;

	/** Opacity of the colour tint over the blurred backdrop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Start", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BackgroundTintAlpha = 0.6f;
};

UCLASS()
class KITHCOLLATERAL_API UKCStartMenu : public UKCCodeWidget
{
	GENERATED_BODY()

public:
	/** UI text table: key -> text. Missing keys show the key itself. */
	UPROPERTY(BlueprintReadWrite, Category = "KC|UI")
	TSoftObjectPtr<UDataTable> TextTable;

	UPROPERTY(BlueprintReadWrite, Category = "KC|UI")
	FKCUIStartMenuConfig Config;

	/** Registering a screen makes its entry selectable. Null = greyed and skipped by navigation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KC|UI")
	TSubclassOf<UUserWidget> SettingsScreenClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KC|UI")
	TSubclassOf<UUserWidget> CreditsScreenClass;

	ESlateVisibility GetPanelVisibility() const { return PanelVisibility; }

	/** Index of the entry with this id, INDEX_NONE if absent. */
	static int32 EntryIndexOf(const TArray<FKCStartEntry>& InEntries, EKCStartEntryId Id);

	/** Set by the save system before AddToViewport. */
	FKCUISaveHeader SaveHeader;

	/** Continue picked: the controller loads the save and starts play. */
	FSimpleMulticastDelegate OnContinueRequested;
	/** New Journey resolved to "start play": normal start state, save untouched. */
	FSimpleMulticastDelegate OnNewJourneyRequested;

protected:
	virtual UWidget* BuildRoot() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	UFUNCTION() void HandleContinue();
	UFUNCTION() void HandleNewJourney();
	UFUNCTION() void HandleSettings();
	UFUNCTION() void HandleCredits();
	UFUNCTION() void HandleQuit();
	UFUNCTION() void HandleConfirmYes();
	UFUNCTION() void HandleConfirmNo();
	// Dynamic delegates carry no payload, so one hover handler per entry id.
	UFUNCTION() void HandleHovered0();
	UFUNCTION() void HandleHovered1();
	UFUNCTION() void HandleHovered2();
	UFUNCTION() void HandleHovered3();
	UFUNCTION() void HandleHovered4();

	virtual void OnChildScreenOpened() override;
	virtual void OnChildScreenClosed() override;

	void FocusEntry(EKCStartEntryId Id);
	void SetPanelVisibility(ESlateVisibility V);
	/** Entry that opened the child screen; focus returns here when it closes. */
	EKCStartEntryId PendingReturn = EKCStartEntryId::Settings;
	void SetFocusIndex(int32 NewIndex);
	void RefreshHighlight();
	void ShowConfirm(bool bShow);
	FText SubtitleText() const;

	TArray<FKCStartEntry> Entries;
	int32 FocusIndex = INDEX_NONE;
	bool bConfirming = false;
	bool bGamepadLast = false;

	// Indexed like Entries (null for a hidden entry).
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> Buttons;
	UPROPERTY(Transient) TObjectPtr<UWidget> ListBox;
	UPROPERTY(Transient) TArray<TObjectPtr<UWidget>> Foreground; // title, list, hint: hidden while a screen is open
	ESlateVisibility PanelVisibility = ESlateVisibility::Visible;
	UPROPERTY(Transient) TObjectPtr<UWidget> ConfirmBox;
	UPROPERTY(Transient) TObjectPtr<UButton> ConfirmYes;
	UPROPERTY(Transient) TObjectPtr<UButton> ConfirmNo;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> KeyChipText;
};
