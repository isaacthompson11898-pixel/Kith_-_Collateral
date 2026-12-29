// Kith & Collateral - Pause menu (M2-TECH-16 d, DEC-0030 code-built, DEC-0038 Settings entry). Dark theme.
// Only calls out: the menu holds no game rule. Pause itself (SetPause, input mode) is the controller's (MERGE_NOTES.md).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "KC/UI/KCCodeWidget.h"
#include "KCPauseMenu.generated.h"

class UButton;

enum class EKCPauseEntryId : uint8
{
	Resume,
	SaveLoad,
	Settings,
	Quit
};

/** One row of the menu: pure data so the list and its skip rule are testable without a widget. */
struct FKCPauseEntry
{
	EKCPauseEntryId Id = EKCPauseEntryId::Resume;
	FName TextKey;
	bool bEnabled = true;
};

UCLASS()
class KITHCOLLATERAL_API UKCPauseMenu : public UKCCodeWidget
{
	GENERATED_BODY()

public:
	/** Resume, Save / Load, Settings, Quit. Save / Load is enabled only once an M2-TECH-10 screen exists; Settings only once a screen is registered. */
	static TArray<FKCPauseEntry> BuildEntries(bool bSaveLoadAvailable, bool bSettingsAvailable);

	/** Next enabled entry from From in direction Step (+1 or -1), wrapping; INDEX_NONE when none. Disabled entries are skipped (DEC-0038). */
	static int32 NextFocusable(const TArray<FKCPauseEntry>& Entries, int32 From, int32 Step);

	/** Index of the entry with this id, INDEX_NONE if absent. Back from a screen puts focus on its entry (M2-TECH-21). */
	static int32 EntryIndexOf(const TArray<FKCPauseEntry>& InEntries, EKCPauseEntryId Id);

	/** Set by M2-TECH-21 (same property the Start menu uses, KCSettingsHook.h). Null = Settings greyed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KC|UI")
	TSubclassOf<UUserWidget> SettingsScreenClass;

	/** Set by M2-TECH-10. Null = Save / Load shown disabled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KC|UI")
	TSubclassOf<UUserWidget> SaveLoadScreenClass;

	/** UI text table; the controller passes it in before AddToViewport. */
	UPROPERTY(BlueprintReadWrite, Category = "KC|UI")
	TSoftObjectPtr<UDataTable> TextTable;

	/** Visibility the Pause panel has now (Hidden while a screen is open). The dim behind it stays. */
	ESlateVisibility GetPanelVisibility() const { return PanelVisibility; }

	/** Fired when Resume is clicked or a pause key is pressed while open; the controller closes the menu and unpauses. */
	FSimpleMulticastDelegate OnResumeRequested;

protected:
	virtual UWidget* BuildRoot() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	UFUNCTION()
	void HandleResume();
	UFUNCTION()
	void HandleSaveLoad();
	UFUNCTION()
	void HandleSettings();
	UFUNCTION()
	void HandleQuit();

	virtual void OnChildScreenOpened() override;
	virtual void OnChildScreenClosed() override;

	void FocusEntry(EKCPauseEntryId Id);
	/** Restyles every row from the focus/hover state through KCUIMenuRows::Resolve; skips when nothing changed unless bForce. */
	void SyncRows(bool bForce);
	void SetPanelVisibility(ESlateVisibility V);

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Panel;
	ESlateVisibility PanelVisibility = ESlateVisibility::Visible;
	/** Entry that opened the child screen; focus returns here when it closes. */
	EKCPauseEntryId PendingReturn = EKCPauseEntryId::Resume;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> Buttons;
	TArray<FKCPauseEntry> Entries;
	int32 LastSelected = INDEX_NONE;
};
