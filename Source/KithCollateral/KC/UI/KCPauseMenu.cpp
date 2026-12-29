#include "KC/UI/KCPauseMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "KC/UI/KCPauseKeys.h"
#include "KC/UI/KCSettingsHook.h"
#include "KC/UI/KCUIMenuState.h"
#include "KC/UI/KCUIText.h"

TArray<FKCPauseEntry> UKCPauseMenu::BuildEntries(bool bSaveLoadAvailable, bool bSettingsAvailable)
{
	// Raw text keys only (DEC-0012): the words live in DT_UIText.
	return {
		{ EKCPauseEntryId::Resume,   TEXT("menu.pause.resume"),   true },
		{ EKCPauseEntryId::SaveLoad, TEXT("menu.pause.saveload"), bSaveLoadAvailable },
		{ EKCPauseEntryId::Settings, TEXT("menu.pause.settings"), bSettingsAvailable },
		{ EKCPauseEntryId::Quit,     TEXT("menu.pause.quit"),     true },
	};
}

int32 UKCPauseMenu::NextFocusable(const TArray<FKCPauseEntry>& InEntries, int32 From, int32 Step)
{
	const int32 Num = InEntries.Num();
	if (Num == 0 || Step == 0) { return INDEX_NONE; }
	const int32 Dir = Step > 0 ? 1 : -1;
	for (int32 n = 1; n <= Num; ++n)
	{
		const int32 i = ((From + Dir * n) % Num + Num) % Num;
		if (InEntries[i].bEnabled) { return i; }
	}
	return INDEX_NONE;
}

UWidget* UKCPauseMenu::BuildRoot()
{
	Entries = BuildEntries(SaveLoadScreenClass != nullptr, KCSettingsHook::IsAvailable(SettingsScreenClass));
	Buttons.Reset();

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Column->AddChildToVerticalBox(MakeMenuTitle(FKCUIText::Resolve(TextTable, TEXT("menu.pause.title"))))->SetPadding(FMargin(MenuStyle().RowPadding));

	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		UButton* Button = MakeMenuRow(FKCUIText::Resolve(TextTable, Entries[i].TextKey), FText::GetEmpty(), NAME_None);
		// Disabled buttons are not focusable, so Slate keyboard, gamepad and mouse navigation skip them.
		Button->SetIsEnabled(Entries[i].bEnabled);
		switch (Entries[i].Id)
		{
		case EKCPauseEntryId::Resume:   Button->OnClicked.AddDynamic(this, &UKCPauseMenu::HandleResume); break;
		case EKCPauseEntryId::SaveLoad: Button->OnClicked.AddDynamic(this, &UKCPauseMenu::HandleSaveLoad); break;
		case EKCPauseEntryId::Settings: Button->OnClicked.AddDynamic(this, &UKCPauseMenu::HandleSettings); break;
		case EKCPauseEntryId::Quit:     Button->OnClicked.AddDynamic(this, &UKCPauseMenu::HandleQuit); break;
		}
		Column->AddChildToVerticalBox(Button)->SetPadding(FMargin(MenuStyle().RowGap));
		Buttons.Add(Button);
	}
	SyncRows(true);

	// Full-screen transparent border that centres the panel.
	UBorder* Root = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Root->SetBrushColor(FLinearColor::Transparent);
	Root->SetHorizontalAlignment(HAlign_Center);
	Root->SetVerticalAlignment(VAlign_Center);
	UBorder* PanelBorder = MakePanel(Column);
	Panel = PanelBorder;
	Root->SetContent(PanelBorder);
	return Root;
}

void UKCPauseMenu::NativeConstruct()
{
	Super::NativeConstruct();
	// Focus starts on Resume so gamepad and keyboard work without a mouse move.
	const int32 First = NextFocusable(Entries, Entries.Num() - 1, 1);
	if (Buttons.IsValidIndex(First)) { Buttons[First]->SetKeyboardFocus(); }
}

void UKCPauseMenu::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	SyncRows(false);
}

void UKCPauseMenu::SyncRows(bool bForce)
{
	// Selected = the row with keyboard/gamepad focus, else the hovered one (ISA-82). Slate moves focus itself here.
	int32 Selected = INDEX_NONE;
	TArray<bool> Enabled;
	for (int32 i = 0; i < Buttons.Num(); ++i)
	{
		Enabled.Add(Entries[i].bEnabled);
		if (Selected == INDEX_NONE && Buttons[i]->HasKeyboardFocus()) { Selected = i; }
	}
	for (int32 i = 0; Selected == INDEX_NONE && i < Buttons.Num(); ++i)
	{
		if (Buttons[i]->IsHovered()) { Selected = i; }
	}
	if (!bForce && Selected == LastSelected) { return; }
	LastSelected = Selected;
	const TArray<FKCMenuRowState> States = KCUIMenuRows::Resolve(Selected, Enabled);
	for (int32 i = 0; i < States.Num(); ++i) { ApplyRowState(Buttons[i], States[i].bSelected, States[i].bEnabled); }
}

FReply UKCPauseMenu::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// The pause key again closes the menu (game input is blocked while paused, so the widget must see it).
	if (KCPauseKeys::IsPauseKey(InKeyEvent.GetKey()))
	{
		HandleResume();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UKCPauseMenu::HandleResume() { OnResumeRequested.Broadcast(); }
void UKCPauseMenu::HandleSaveLoad()
{
	PendingReturn = EKCPauseEntryId::SaveLoad;
	OpenChildScreen(SaveLoadScreenClass);
}

void UKCPauseMenu::HandleSettings()
{
	PendingReturn = EKCPauseEntryId::Settings;
	OpenChildScreen(SettingsScreenClass);
}

int32 UKCPauseMenu::EntryIndexOf(const TArray<FKCPauseEntry>& InEntries, EKCPauseEntryId Id)
{
	return InEntries.IndexOfByPredicate([Id](const FKCPauseEntry& E) { return E.Id == Id; });
}

void UKCPauseMenu::FocusEntry(EKCPauseEntryId Id)
{
	const int32 Index = EntryIndexOf(Entries, Id);
	if (Buttons.IsValidIndex(Index) && Entries[Index].bEnabled) { Buttons[Index]->SetKeyboardFocus(); }
}

void UKCPauseMenu::HandleQuit()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UKCPauseMenu::OnChildScreenOpened()
{
	SetPanelVisibility(ESlateVisibility::Hidden); // the child would show over the Pause panel otherwise
}

void UKCPauseMenu::OnChildScreenClosed()
{
	SetPanelVisibility(ESlateVisibility::Visible); // before focus: hidden buttons cannot take it
	FocusEntry(PendingReturn); // Back returns focus to the entry that opened it
}

void UKCPauseMenu::SetPanelVisibility(ESlateVisibility V)
{
	PanelVisibility = V;
	if (Panel) { Panel->SetVisibility(V); }
}
