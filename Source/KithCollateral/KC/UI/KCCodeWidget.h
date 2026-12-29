// Kith & Collateral - code-built widget base (M2-TECH-16 a, DEC-0030): no Widget Blueprint. Subclasses override BuildRoot.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "KC/UI/KCUITheme.h"
#include "KCCodeWidget.generated.h"

class UBorder;
class UButton;
class UHorizontalBox;
class UTextBlock;

enum class EKCUIThemeKind : uint8
{
	Dark,
	Light
};

UCLASS(Abstract)
class KITHCOLLATERAL_API UKCCodeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Themes come in by value so the widget does not depend on the tuning asset being edited. Call before AddToViewport. */
	void SetTheme(const FKCUIThemeDark& InTheme);
	void SetTheme(const FKCUIThemeLight& InTheme);
	EKCUIThemeKind GetThemeKind() const { return ThemeKind; }

	/** Turns the dim layer on (DEC-0039). Default is off. Call before AddToViewport. */
	void SetDimLayer(const FKCUIOverlay& In);
	bool HasDimLayer() const { return bDimLayer; }
	float GetDimOpacity() const { return Overlay.DimOpacity; }
	/** Screens opened from a menu keep its theme and dim. */
	void CopyLookFrom(const UKCCodeWidget& Caller);
	/** Theme only, dim stays off: Pause already dims behind its screens, a second layer would stack (DEC-0039). */
	void CopyThemeOnly(const UKCCodeWidget& Caller);

	/** Fired after CloseScreen removed this screen; the opening menu binds it to put focus back on its entry (M2-TECH-21). */
	FSimpleMulticastDelegate OnScreenClosed;
	/** Removes this screen from the viewport, then fires OnScreenClosed. */
	void CloseScreen();

	/** Opens a child screen over this one with this menu's theme. Returns it, or null if the class is unset or fails to build.
	 *  The menu gets OnChildScreenOpened / OnChildScreenClosed so it can hide its panel and return focus. */
	UKCCodeWidget* OpenChildScreen(TSubclassOf<UUserWidget> ScreenClass);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Called after a child screen is added. Default: nothing. */
	virtual void OnChildScreenOpened() {}
	/** Called after a child screen closes. Default: nothing. */
	virtual void OnChildScreenClosed() {}

	/** Build the tree here; return its root (or null for an empty widget). */
	virtual UWidget* BuildRoot() { return nullptr; }

	/** Text in the colour and font size of the active theme. */
	UTextBlock* MakeLabel(const FText& Text);
	/** Dark theme: outlined panel with padding. Light theme: plain background border. */
	UBorder* MakePanel(UWidget* Content);

	/** ISA-82 menu look: bordered panel with min width and padding from the theme's Menu style. MakePanel forwards here. */
	UBorder* MakeMenuPanel(UWidget* Content);
	/** Panel title in the theme's title size and colour. */
	UTextBlock* MakeMenuTitle(const FText& Text);
	/** Transparent button (no default grey) holding an outline border, icon slot (hidden unless IconId loads), label, optional subtitle. Starts in the Normal state. */
	UButton* MakeMenuRow(const FText& Label, const FText& Subtitle = FText::GetEmpty(), FName IconId = NAME_None);
	/** Restyles a row made by MakeMenuRow from KCUIMenuStyle::ResolveRowStyle. */
	void ApplyRowState(UButton* Row, bool bSelected, bool bEnabled);
	/** The row's icon + text line, for screens that add a value widget (Settings). Its text column is set to fill. Null if Row is not a menu row. */
	UHorizontalBox* RowLine(UButton* Row);
	/** Theme font at Size, or the engine face DefaultTypeface when the theme font is missing. Logs KC_UI_FONT once per widget. */
	FSlateFontInfo MakeFont(int32 Size, const char* DefaultTypeface);
	const FKCUIIconSet& IconSet() const { return ThemeKind == EKCUIThemeKind::Dark ? Dark.Icons : Light.Icons; }
	const FKCUIPanelStyle& MenuStyle() const { return ThemeKind == EKCUIThemeKind::Dark ? Dark.Menu : Light.Menu; }

	FKCUIThemeDark Dark;
	FKCUIThemeLight Light;
	EKCUIThemeKind ThemeKind = EKCUIThemeKind::Dark;
	FKCUIOverlay Overlay;
	bool bDimLayer = false;
	bool bFontLogged = false;

private:
	void HandleChildScreenClosed() { OnChildScreenClosed(); }
};
