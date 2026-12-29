#include "KC/UI/KCSettingsScreen.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "InputCoreTypes.h"
#include "KC/KCGameInstance.h"
#include "KC/UI/KCUIMenuState.h"
#include "KC/UI/KCUIText.h"

namespace
{
	// Raw text keys. The words live in the UI text table.
	const FName KeyTitle(TEXT("kc.settings.title"));
	const FName KeyOn(TEXT("kc.settings.on"));
	const FName KeyOff(TEXT("kc.settings.off"));

	FName LabelKey(EKCSettingsRow Row)
	{
		switch (Row)
		{
		case EKCSettingsRow::MasterVolume: return TEXT("kc.settings.master_volume");
		case EKCSettingsRow::Fullscreen:   return TEXT("kc.settings.fullscreen");
		case EKCSettingsRow::Back:         return TEXT("menu.settings.back");
		}
		return NAME_None;
	}
}

UWidget* UKCSettingsScreen::BuildRoot()
{
	RowIds = KCSettingsModel::Rows();
	Buttons.Reset(); ValueTexts.Reset();

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Column->AddChildToVerticalBox(MakeMenuTitle(FKCUIText::Resolve(TextTable, KeyTitle)))->SetPadding(FMargin(MenuStyle().RowPadding));

	for (EKCSettingsRow Row : RowIds)
	{
		UButton* Button = MakeMenuRow(FKCUIText::Resolve(TextTable, LabelKey(Row)));
		// The value sits at the right of the row's text line.
		UTextBlock* Value = MakeLabel(FText::GetEmpty());
		if (UHorizontalBox* Line = RowLine(Button))
		{
			UHorizontalBoxSlot* ValueSlot = Line->AddChildToHorizontalBox(Value);
			ValueSlot->SetVerticalAlignment(VAlign_Center);
		}
		switch (Row)
		{
		case EKCSettingsRow::Fullscreen: Button->OnClicked.AddDynamic(this, &UKCSettingsScreen::HandleFullscreenClicked); break;
		case EKCSettingsRow::Back:       Button->OnClicked.AddDynamic(this, &UKCSettingsScreen::HandleBackClicked); break;
		default: break; // volume changes with Left / Right
		}
		Column->AddChildToVerticalBox(Button)->SetPadding(FMargin(MenuStyle().RowGap));
		Buttons.Add(Button);
		ValueTexts.Add(Value);
	}

	// Full-screen transparent border that centres the panel, same as the Pause menu.
	UBorder* Root = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Root->SetBrushColor(FLinearColor::Transparent);
	Root->SetHorizontalAlignment(HAlign_Center);
	Root->SetVerticalAlignment(VAlign_Center);
	Root->SetContent(MakePanel(Column));
	return Root;
}

void UKCSettingsScreen::NativeConstruct()
{
	Super::NativeConstruct();
	if (UKCGameInstance* GI = GetGameInstance<UKCGameInstance>()) { Values = GI->GetSettings(); }
	SetFocusIndex(0);
}

void UKCSettingsScreen::SetFocusIndex(int32 NewIndex)
{
	FocusIndex = NewIndex;
	RefreshRows();
	if (Buttons.IsValidIndex(FocusIndex)) { Buttons[FocusIndex]->SetKeyboardFocus(); }
}

void UKCSettingsScreen::RefreshRows()
{
	TArray<bool> Enabled;
	for (int32 i = 0; i < RowIds.Num(); ++i) { Enabled.Add(true); }
	const TArray<FKCMenuRowState> States = KCUIMenuRows::Resolve(FocusIndex, Enabled);
	for (int32 i = 0; i < Buttons.Num() && i < States.Num(); ++i)
	{
		ApplyRowState(Buttons[i], States[i].bSelected, States[i].bEnabled);
		ValueTexts[i]->SetText(ValueText(RowIds[i]));
		const FKCUIRowStyle Style = KCUIMenuStyle::ResolveRowStyle(MenuStyle(), States[i].bSelected, States[i].bEnabled);
		ValueTexts[i]->SetColorAndOpacity(FSlateColor(Style.TextColor));
	}
}

FText UKCSettingsScreen::ValueText(EKCSettingsRow Row) const
{
	switch (Row)
	{
	case EKCSettingsRow::MasterVolume: return FText::AsNumber(Values.MasterVolume);
	case EKCSettingsRow::Fullscreen:   return FKCUIText::Resolve(TextTable, Values.bFullscreen ? KeyOn : KeyOff);
	case EKCSettingsRow::Back:         break;
	}
	return FText::GetEmpty();
}

void UKCSettingsScreen::ApplyRow(EKCSettingsRow Row, int32 Step)
{
	const FKCSettingsValues Next = KCSettingsModel::Adjust(Values, Row, Step);
	if (Next.MasterVolume == Values.MasterVolume && Next.bFullscreen == Values.bFullscreen) { return; }
	Values = Next;
	if (UKCGameInstance* GI = GetGameInstance<UKCGameInstance>()) { GI->SetSettings(Values); }
	RefreshRows();
	OnSettingsChanged.Broadcast(Values);
}

FReply UKCSettingsScreen::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
	{
		CloseScreen();
		return FReply::Handled();
	}
	int32 Move = 0;
	if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up) { Move = -1; }
	else if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down) { Move = 1; }
	if (Move != 0)
	{
		const int32 Next = KCSettingsModel::NextRow(RowIds.Num(), FocusIndex, Move);
		if (Next != INDEX_NONE) { SetFocusIndex(Next); }
		return FReply::Handled();
	}
	int32 Change = 0;
	if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left) { Change = -1; }
	else if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right) { Change = 1; }
	if (Change != 0 && RowIds.IsValidIndex(FocusIndex))
	{
		ApplyRow(RowIds[FocusIndex], Change);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UKCSettingsScreen::HandleFullscreenClicked() { ApplyRow(EKCSettingsRow::Fullscreen, 1); }
void UKCSettingsScreen::HandleBackClicked() { CloseScreen(); }
