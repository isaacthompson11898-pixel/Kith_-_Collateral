#include "KC/UI/KCStartMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BackgroundBlur.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "KC/UI/KCSettingsHook.h"
#include "KC/UI/KCUIMenuState.h"
#include "KC/UI/KCUIText.h"

namespace
{
	// Raw text keys. The words live in the UI text table.
	const FName KeyStartTitle(TEXT("game.title"));
	const FName KeySelect(TEXT("menu.start.select"));
	const FName KeyConfirmBody(TEXT("menu.start.confirm.body"));
	const FName KeyConfirmYes(TEXT("menu.start.confirm.yes"));
	const FName KeyConfirmNo(TEXT("menu.start.confirm.no"));
	const TCHAR* const ArgDay = TEXT("Day");
	const TCHAR* const ArgHub = TEXT("Hub");

	void Anchor(UWidget* Child, UCanvasPanel* Canvas, const FVector2D& Fraction)
	{
		if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(Child))
		{
			S->SetAnchors(FAnchors(Fraction.X, Fraction.Y));
			S->SetAlignment(FVector2D(0.f, 0.f));
			S->SetPosition(FVector2D::ZeroVector);
			S->SetAutoSize(true);
		}
	}

	void Fill(UWidget* Child, UCanvasPanel* Canvas)
	{
		if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(Child))
		{
			S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			S->SetOffsets(FMargin(0.f));
		}
	}
}

int32 UKCStartMenu::EntryIndexOf(const TArray<FKCStartEntry>& InEntries, EKCStartEntryId Id)
{
	return InEntries.IndexOfByPredicate([Id](const FKCStartEntry& E) { return E.Id == Id; });
}

void UKCStartMenu::FocusEntry(EKCStartEntryId Id)
{
	const int32 Index = EntryIndexOf(Entries, Id);
	if (Entries.IsValidIndex(Index) && Entries[Index].IsFocusable()) { SetFocusIndex(Index); }
}

FText UKCStartMenu::SubtitleText() const
{
	const FName Key = KCStartMenuModel::SubtitleKey(SaveHeader);
	if (Key.IsNone()) { return FText::GetEmpty(); }
	FFormatNamedArguments Args;
	Args.Add(ArgDay, FText::AsNumber(SaveHeader.Day));
	if (!SaveHeader.LastHubId.IsNone())
	{
		Args.Add(ArgHub, FKCUIText::Resolve(TextTable, KCStartMenuModel::HubNameKey(SaveHeader.LastHubId)));
	}
	return FKCUIText::Resolve(TextTable, Key, Args);
}

UWidget* UKCStartMenu::BuildRoot()
{
	Entries = KCStartMenuModel::BuildEntries(SaveHeader,
		KCSettingsHook::IsAvailable(SettingsScreenClass), Config.bShowSettingsEntry,
		CreditsScreenClass != nullptr, Config.bShowCreditsEntry);
	Buttons.Reset(); Foreground.Reset();

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());

	// Blurred backdrop with a colour tint over it. Only this layer is blurred; the title, list and icons sit on top and stay sharp.
	FLinearColor TintColor = Light.BackgroundColor;
	TintColor.A = Config.BackgroundTintAlpha;
	UBorder* Tint = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Tint->SetBrushColor(TintColor);
	UBackgroundBlur* Ground = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass());
	Ground->SetBlurStrength(Config.BackgroundBlurStrength);
	Ground->SetContent(Tint);
	Fill(Ground, Canvas);

	// Entries. Hidden entries get no row; greyed ones are disabled so Slate also skips them.
	UVerticalBox* List = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		if (!Entries[i].bVisible)
		{
			Buttons.Add(nullptr);
			continue;
		}
		const bool bContinue = Entries[i].Id == EKCStartEntryId::Continue;
		UButton* Button = MakeMenuRow(FKCUIText::Resolve(TextTable, Entries[i].TextKey), bContinue ? SubtitleText() : FText::GetEmpty());
		Buttons.Add(Button);
		Button->SetIsEnabled(!Entries[i].bGreyed); // greyed = dimmed and not focusable

		switch (Entries[i].Id)
		{
		case EKCStartEntryId::Continue:   Button->OnClicked.AddDynamic(this, &UKCStartMenu::HandleContinue);   Button->OnHovered.AddDynamic(this, &UKCStartMenu::HandleHovered0); break;
		case EKCStartEntryId::NewJourney: Button->OnClicked.AddDynamic(this, &UKCStartMenu::HandleNewJourney); Button->OnHovered.AddDynamic(this, &UKCStartMenu::HandleHovered1); break;
		case EKCStartEntryId::Settings:   Button->OnClicked.AddDynamic(this, &UKCStartMenu::HandleSettings);   Button->OnHovered.AddDynamic(this, &UKCStartMenu::HandleHovered2); break;
		case EKCStartEntryId::Credits:    Button->OnClicked.AddDynamic(this, &UKCStartMenu::HandleCredits);    Button->OnHovered.AddDynamic(this, &UKCStartMenu::HandleHovered3); break;
		case EKCStartEntryId::Quit:       Button->OnClicked.AddDynamic(this, &UKCStartMenu::HandleQuit);       Button->OnHovered.AddDynamic(this, &UKCStartMenu::HandleHovered4); break;
		}
		List->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 0.f, 0.f, Light.ListSpacing));
	}
	ListBox = List;

	// Confirm step: No (Cancel) focused by default, shown only when a save exists.
	UVerticalBox* ConfirmCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	ConfirmCol->AddChildToVerticalBox(MakeLabel(FKCUIText::Resolve(TextTable, KeyConfirmBody)))->SetPadding(FMargin(Config.EntryPadding));
	ConfirmYes = MakeMenuRow(FKCUIText::Resolve(TextTable, KeyConfirmYes));
	ConfirmYes->OnClicked.AddDynamic(this, &UKCStartMenu::HandleConfirmYes);
	ConfirmNo = MakeMenuRow(FKCUIText::Resolve(TextTable, KeyConfirmNo));
	ConfirmNo->OnClicked.AddDynamic(this, &UKCStartMenu::HandleConfirmNo);
	ConfirmCol->AddChildToVerticalBox(ConfirmYes)->SetPadding(FMargin(Config.EntryPadding));
	ConfirmCol->AddChildToVerticalBox(ConfirmNo)->SetPadding(FMargin(Config.EntryPadding));
	ConfirmBox = MakePanel(ConfirmCol);
	ConfirmBox->SetVisibility(ESlateVisibility::Collapsed);

	// Title: the game title text with a plain underline.
	UVerticalBox* TitleBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UTextBlock* Title = MakeMenuTitle(FKCUIText::Resolve(TextTable, KeyStartTitle));
	TitleBox->AddChildToVerticalBox(Title);
	USizeBox* Line = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Line->SetHeightOverride(Config.TitleUnderlineThickness);
	UBorder* LineFill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	LineFill->SetBrushColor(Light.TextColor);
	Line->SetContent(LineFill);
	TitleBox->AddChildToVerticalBox(Line);
	Anchor(TitleBox, Canvas, Config.TitlePosition);
	Foreground.Add(TitleBox);

	// List and confirm share the list position; confirm replaces the list in place.
	Foreground.Add(List);
	Anchor(List, Canvas, Light.ListPosition);
	Anchor(ConfirmBox, Canvas, Light.ListPosition);

	// Key hint: chip + "Select". The chip text follows the last input device (NativeOnKeyDown).
	UHorizontalBox* Hint = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	KeyChipText = MakeLabel(EKeys::Enter.GetDisplayName());
	UBorder* ChipOuter = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	ChipOuter->SetBrushColor(Light.KeyChipOutlineColor);
	ChipOuter->SetPadding(FMargin(Config.KeyChipOutlineWidth));
	UBorder* ChipInner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	ChipInner->SetBrushColor(Light.BackgroundColor);
	ChipInner->SetPadding(FMargin(Config.EntryPadding));
	ChipInner->SetContent(KeyChipText);
	ChipOuter->SetContent(ChipInner);
	Hint->AddChildToHorizontalBox(ChipOuter)->SetPadding(FMargin(0.f, 0.f, Config.EntryPadding, 0.f));
	Hint->AddChildToHorizontalBox(MakeLabel(FKCUIText::Resolve(TextTable, KeySelect)));
	Anchor(Hint, Canvas, Config.HintPosition);
	Foreground.Add(Hint);

	return Canvas;
}

void UKCStartMenu::NativeConstruct()
{
	Super::NativeConstruct();
	SetFocusIndex(KCStartMenuModel::InitialFocus(Entries));
}

void UKCStartMenu::SetFocusIndex(int32 NewIndex)
{
	FocusIndex = NewIndex;
	RefreshHighlight();
	if (Buttons.IsValidIndex(FocusIndex) && Buttons[FocusIndex] && !bConfirming) { Buttons[FocusIndex]->SetKeyboardFocus(); }
}

void UKCStartMenu::RefreshHighlight()
{
	// Selected = the model's focus row; a greyed row is never selected.
	TArray<bool> Enabled;
	for (const FKCStartEntry& E : Entries) { Enabled.Add(E.IsFocusable()); }
	const TArray<FKCMenuRowState> States = KCUIMenuRows::Resolve(bConfirming ? INDEX_NONE : FocusIndex, Enabled);
	for (int32 r = 0; r < Buttons.Num() && r < States.Num(); ++r)
	{
		if (Buttons[r]) { ApplyRowState(Buttons[r], States[r].bSelected, !Entries[r].bGreyed); }
	}
}

void UKCStartMenu::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bConfirming || !ConfirmYes || !ConfirmNo) { return; }
	// Slate moves focus between Yes and No itself; the selected look follows it.
	ApplyRowState(ConfirmYes, ConfirmYes->HasKeyboardFocus(), true);
	ApplyRowState(ConfirmNo, ConfirmNo->HasKeyboardFocus(), true);
}

void UKCStartMenu::ShowConfirm(bool bShow)
{
	bConfirming = bShow;
	if (ListBox) { ListBox->SetVisibility(bShow ? ESlateVisibility::Collapsed : ESlateVisibility::Visible); }
	if (ConfirmBox) { ConfirmBox->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed); }
	if (bShow)
	{
		if (ConfirmNo) { ConfirmNo->SetKeyboardFocus(); }
	}
	else
	{
		SetFocusIndex(FocusIndex);
	}
}

FReply UKCStartMenu::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	bGamepadLast = Key.IsGamepadKey();
	if (KeyChipText)
	{
		KeyChipText->SetText(bGamepadLast ? EKeys::Gamepad_FaceButton_Bottom.GetDisplayName() : EKeys::Enter.GetDisplayName());
	}
	if (bConfirming)
	{
		if (Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Escape) { HandleConfirmNo(); return FReply::Handled(); }
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent); // buttons handle accept; Slate moves between Yes and No
	}
	int32 Step = 0;
	if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up) { Step = -1; }
	else if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down) { Step = 1; }
	if (Step != 0)
	{
		// The model decides where focus lands, so greyed entries are skipped.
		const int32 Next = KCStartMenuModel::NextFocusable(Entries, FocusIndex, Step);
		if (Next != INDEX_NONE) { SetFocusIndex(Next); }
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UKCStartMenu::HandleContinue() { OnContinueRequested.Broadcast(); }

void UKCStartMenu::HandleNewJourney()
{
	if (KCStartMenuModel::NeedsNewJourneyConfirm(SaveHeader)) { ShowConfirm(true); }
	else if (KCStartMenuModel::ResolveNewJourney(SaveHeader, false)) { OnNewJourneyRequested.Broadcast(); }
}

void UKCStartMenu::HandleConfirmYes()
{
	if (KCStartMenuModel::ResolveNewJourney(SaveHeader, true))
	{
		ShowConfirm(false);
		OnNewJourneyRequested.Broadcast(); // the save is not touched
	}
}

void UKCStartMenu::HandleConfirmNo() { ShowConfirm(false); }

void UKCStartMenu::HandleSettings()
{
	PendingReturn = EKCStartEntryId::Settings;
	OpenChildScreen(SettingsScreenClass);
}

void UKCStartMenu::HandleCredits()
{
	PendingReturn = EKCStartEntryId::Credits;
	OpenChildScreen(CreditsScreenClass);
}

void UKCStartMenu::OnChildScreenOpened()
{
	SetPanelVisibility(ESlateVisibility::Hidden); // the child would draw over the title, list and hint otherwise
}

void UKCStartMenu::SetPanelVisibility(ESlateVisibility V)
{
	PanelVisibility = V;
	for (UWidget* W : Foreground)
	{
		if (W) { W->SetVisibility(V); }
	}
}

void UKCStartMenu::OnChildScreenClosed()
{
	SetPanelVisibility(ESlateVisibility::Visible); // before focus: hidden buttons cannot take it
	FocusEntry(PendingReturn); // Back returns focus to the entry that opened it
}

void UKCStartMenu::HandleQuit()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

// Hover moves focus only onto a focusable entry.
#define KC_HOVER(N) void UKCStartMenu::HandleHovered##N() { if (Entries.IsValidIndex(N) && Entries[N].IsFocusable() && !bConfirming) { SetFocusIndex(N); } }
KC_HOVER(0) KC_HOVER(1) KC_HOVER(2) KC_HOVER(3) KC_HOVER(4)
#undef KC_HOVER
