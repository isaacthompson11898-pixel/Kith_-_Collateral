#include "KC/UI/KCCodeWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Styling/SlateBrush.h"
#include "Components/BackgroundBlur.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/CoreStyle.h"

void UKCCodeWidget::SetTheme(const FKCUIThemeDark& InTheme)
{
	Dark = InTheme;
	ThemeKind = EKCUIThemeKind::Dark;
}

void UKCCodeWidget::SetTheme(const FKCUIThemeLight& InTheme)
{
	Light = InTheme;
	ThemeKind = EKCUIThemeKind::Light;
}

void UKCCodeWidget::SetDimLayer(const FKCUIOverlay& In)
{
	Overlay = In;
	bDimLayer = true;
}

void UKCCodeWidget::CopyThemeOnly(const UKCCodeWidget& Caller)
{
	Dark = Caller.Dark;
	Light = Caller.Light;
	ThemeKind = Caller.ThemeKind;
	bDimLayer = false;
}

void UKCCodeWidget::CopyLookFrom(const UKCCodeWidget& Caller)
{
	CopyThemeOnly(Caller);
	Overlay = Caller.Overlay;
	bDimLayer = Caller.bDimLayer;
}

void UKCCodeWidget::CloseScreen()
{
	RemoveFromParent();
	OnScreenClosed.Broadcast();
}

UKCCodeWidget* UKCCodeWidget::OpenChildScreen(TSubclassOf<UUserWidget> ScreenClass)
{
	if (!ScreenClass) { return nullptr; }
	UUserWidget* Screen = CreateWidget<UUserWidget>(GetOwningPlayer(), ScreenClass);
	if (!Screen) { return nullptr; }
	UKCCodeWidget* Code = Cast<UKCCodeWidget>(Screen);
	if (Code)
	{
		Code->CopyThemeOnly(*this); // same look; the dim stays on the parent only
		Code->OnScreenClosed.AddUObject(this, &UKCCodeWidget::HandleChildScreenClosed);
	}
	Screen->AddToViewport();
	OnChildScreenOpened();
	return Code;
}

TSharedRef<SWidget> UKCCodeWidget::RebuildWidget()
{
	// Build the tree once, before UUserWidget wraps the root; there is no WBP to supply it.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UWidget* Root = BuildRoot();
		if (bDimLayer)
		{
			// Dim first (behind), menu on top, both filling the screen.
			UOverlay* Stack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Dim->SetBrushColor(KCUIOverlay::ResolveDimColor(Overlay));
			// Blur sits behind the dim tint, so only the scene is softened; the menu on top stays sharp.
			UWidget* Behind = Dim;
			if (Overlay.BlurStrength > 0.f)
			{
				UBackgroundBlur* Blur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass());
				Blur->SetBlurStrength(Overlay.BlurStrength);
				Blur->SetContent(Dim);
				Behind = Blur;
			}
			UWidget* Children[2] = { Behind, Root };
			for (UWidget* Child : Children)
			{
				if (!Child) { continue; }
				UOverlaySlot* OverlaySlot = Stack->AddChildToOverlay(Child);
				OverlaySlot->SetHorizontalAlignment(HAlign_Fill);
				OverlaySlot->SetVerticalAlignment(VAlign_Fill);
			}
			Root = Stack;
		}
		WidgetTree->RootWidget = Root;
	}
	return Super::RebuildWidget();
}

FSlateFontInfo UKCCodeWidget::MakeFont(int32 Size, const char* DefaultTypeface)
{
	const TSoftObjectPtr<UObject>& FontRef = ThemeKind == EKCUIThemeKind::Dark ? Dark.Font : Light.Font;
	UObject* FontObject = FontRef.LoadSynchronous();
	if (!bFontLogged)
	{
		bFontLogged = true;
		UE_LOG(LogTemp, Display, TEXT("KC_UI_FONT path=%s loaded=%d"), *FontRef.ToString(), FontObject != nullptr);
	}
	// Special Elite has a Regular face only: Bold is ignored on the custom path, no fake bold.
	if (KCUIFont::Choose(FontObject != nullptr) == EKCUIFontChoice::Custom)
	{
		return FSlateFontInfo(FontObject, Size);
	}
	return FCoreStyle::GetDefaultFontStyle(DefaultTypeface, Size);
}

UTextBlock* UKCCodeWidget::MakeLabel(const FText& Text)
{
	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	const bool bDark = ThemeKind == EKCUIThemeKind::Dark;
	Label->SetText(Text);
	Label->SetColorAndOpacity(FSlateColor(bDark ? Dark.TextColor : Light.TextColor));
	Label->SetFont(MakeFont(bDark ? Dark.FontSize : Light.EntryFontSize, "Regular"));
	return Label;
}

UBorder* UKCCodeWidget::MakePanel(UWidget* Content)
{
	return MakeMenuPanel(Content);
}

UBorder* UKCCodeWidget::MakeMenuPanel(UWidget* Content)
{
	const FKCUIPanelStyle& M = MenuStyle();
	// Outline = an outer border in the border colour whose padding is the border width.
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	UBorder* Inner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Width->SetMinDesiredWidth(M.MinWidth);
	Width->SetContent(Content);
	Inner->SetBrushColor(M.Fill);
	Inner->SetPadding(FMargin(M.Padding));
	Inner->SetContent(Width);
	Panel->SetBrushColor(M.BorderColor);
	Panel->SetPadding(FMargin(M.BorderWidth));
	Panel->SetContent(Inner);
	return Panel;
}

UTextBlock* UKCCodeWidget::MakeMenuTitle(const FText& Text)
{
	const FKCUIPanelStyle& M = MenuStyle();
	UTextBlock* Title = MakeLabel(Text);
	Title->SetColorAndOpacity(FSlateColor(M.TitleColor));
	Title->SetFont(MakeFont(M.TitleFontSize, "Bold"));
	return Title;
}

UButton* UKCCodeWidget::MakeMenuRow(const FText& Label, const FText& Subtitle, FName IconId)
{
	const FKCUIPanelStyle& M = MenuStyle();
	UButton* Row = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle Clear;
	Clear.SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource()).SetDisabled(FSlateNoResource());
	Row->SetStyle(Clear);

	UBorder* Outline = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	UBorder* Fill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	USizeBox* Icon = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	UVerticalBox* Text = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UTextBlock* Sub = MakeLabel(Subtitle);
	Sub->SetFont(MakeFont(M.SubtitleFontSize, "Regular"));
	Sub->SetVisibility(Subtitle.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Icon->SetWidthOverride(M.IconSlotSize);
	Icon->SetHeightOverride(M.IconSlotSize);
	Icon->SetVisibility(ESlateVisibility::Collapsed); // stays hidden when the row has no icon or its texture is missing
	bool bIcon = false;
	if (UTexture2D* Tex = IconId.IsNone() ? nullptr : IconSet().Find(IconId))
	{
		UImage* Picture = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Picture->SetBrushFromTexture(Tex);
		Icon->SetContent(Picture);
		Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
		bIcon = true;
	}
	Text->AddChildToVerticalBox(MakeLabel(Label));
	Text->AddChildToVerticalBox(Sub);
	UHorizontalBoxSlot* IconSlot = Line->AddChildToHorizontalBox(Icon);
	IconSlot->SetVerticalAlignment(VAlign_Center);
	if (bIcon) { IconSlot->SetPadding(FMargin(0.f, 0.f, M.RowPadding, 0.f)); }
	Line->AddChildToHorizontalBox(Text);
	Fill->SetPadding(FMargin(M.RowPadding));
	Fill->SetContent(Line);
	Outline->SetContent(Fill);
	USizeBox* Height = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Height->SetMinDesiredHeight(M.RowHeight);
	Height->SetContent(Outline);
	Row->SetContent(Height);
	ApplyRowState(Row, false, true);
	return Row;
}

UHorizontalBox* UKCCodeWidget::RowLine(UButton* Row)
{
	USizeBox* Height = Row ? Cast<USizeBox>(Row->GetContent()) : nullptr;
	UBorder* Outline = Height ? Cast<UBorder>(Height->GetContent()) : nullptr;
	UBorder* Fill = Outline ? Cast<UBorder>(Outline->GetContent()) : nullptr;
	UHorizontalBox* Line = Fill ? Cast<UHorizontalBox>(Fill->GetContent()) : nullptr;
	if (Line && Line->GetChildrenCount() > 1)
	{
		if (UHorizontalBoxSlot* S = Cast<UHorizontalBoxSlot>(Line->GetChildAt(1)->Slot)) { S->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); }
	}
	return Line;
}

void UKCCodeWidget::ApplyRowState(UButton* Row, bool bSelected, bool bEnabled)
{
	USizeBox* Height = Row ? Cast<USizeBox>(Row->GetContent()) : nullptr;
	UBorder* Outline = Height ? Cast<UBorder>(Height->GetContent()) : nullptr;
	UBorder* Fill = Outline ? Cast<UBorder>(Outline->GetContent()) : nullptr;
	UHorizontalBox* Line = Fill ? Cast<UHorizontalBox>(Fill->GetContent()) : nullptr;
	UVerticalBox* Text = Line ? Cast<UVerticalBox>(Line->GetChildAt(1)) : nullptr;
	if (!Text) { return; }
	const FKCMenuRowStyle S = KCUIMenuStyle::ResolveRowStyle(MenuStyle(), bSelected, bEnabled);
	Outline->SetBrushColor(S.OutlineColor);
	Outline->SetPadding(FMargin(S.OutlineWidth));
	Fill->SetBrushColor(S.Fill);
	// Icon tint = the row's text colour, so it greys and highlights with the label.
	if (USizeBox* IconBox = Cast<USizeBox>(Line->GetChildAt(0)))
	{
		if (UImage* Picture = Cast<UImage>(IconBox->GetContent())) { Picture->SetColorAndOpacity(S.TextColor); }
	}
	for (UWidget* Child : Text->GetAllChildren())
	{
		if (UTextBlock* T = Cast<UTextBlock>(Child)) { T->SetColorAndOpacity(FSlateColor(S.TextColor)); }
	}
}
