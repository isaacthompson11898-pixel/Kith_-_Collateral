// Kith & Collateral - UI themes. Colours and sizes only; art (fonts, icons, backdrops) is wired in later.
#pragma once

#include "CoreMinimal.h"
#include "KC/UI/KCUIIcons.h"
#include "KCUITheme.generated.h"

/** One menu row state: fill, outline, text (ISA-82, DEC-0038). Defaults are the dark "selected" look; themes override. */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCUIRowStyle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Row")
	FLinearColor Fill = FLinearColor(0.f, 0.f, 0.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Row")
	FLinearColor OutlineColor = FLinearColor(0.95f, 0.65f, 0.15f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Row", meta = (ClampMin = "0.0"))
	float OutlineWidth = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Row")
	FLinearColor TextColor = FLinearColor(0.95f, 0.85f, 0.6f, 1.f);
};

/** Menu panel and row look shared by Pause, Start, Settings (ISA-82). Defaults = dark amber terminal (01-pause.png). */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCUIPanelStyle
{
	GENERATED_BODY()

	FKCUIPanelStyle()
	{
		RowSelected.Fill = FLinearColor(0.95f, 0.65f, 0.15f, 1.f);        // solid amber
		RowSelected.TextColor = FLinearColor(0.04f, 0.035f, 0.03f, 1.f);  // dark text on amber
		RowDisabled.OutlineColor = FLinearColor(0.4f, 0.3f, 0.12f, 0.6f);
		RowDisabled.TextColor = FLinearColor(0.45f, 0.4f, 0.3f, 0.7f);
	}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel")
	FLinearColor Fill = FLinearColor(0.04f, 0.035f, 0.03f, 0.88f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel")
	FLinearColor BorderColor = FLinearColor(0.95f, 0.65f, 0.15f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel", meta = (ClampMin = "0.0"))
	float BorderWidth = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel", meta = (ClampMin = "0.0"))
	float MinWidth = 360.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel", meta = (ClampMin = "0.0"))
	float Padding = 24.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel")
	int32 TitleFontSize = 28;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel")
	FLinearColor TitleColor = FLinearColor(0.95f, 0.65f, 0.15f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel")
	FKCUIRowStyle RowNormal;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel")
	FKCUIRowStyle RowSelected;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel")
	FKCUIRowStyle RowDisabled;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel", meta = (ClampMin = "0.0"))
	float RowHeight = 44.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel", meta = (ClampMin = "0.0"))
	float RowGap = 8.f;

	/** Empty icon slot beside the label; hidden when no icon is set (icons are Isaac's, N30). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel", meta = (ClampMin = "0.0"))
	float IconSlotSize = 28.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel")
	int32 SubtitleFontSize = 14;

	/** Padding inside a row, between its outline and its label. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Panel", meta = (ClampMin = "0.0"))
	float RowPadding = 12.f;
};

/** Pause, Save/Load, prompt, toasts, HUD overlay. */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCUIThemeDark
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Dark")
	FLinearColor PanelColor = FLinearColor(0.04f, 0.035f, 0.03f, 0.88f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Dark")
	FLinearColor OutlineColor = FLinearColor(0.95f, 0.65f, 0.15f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Dark")
	float OutlineWidth = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Dark")
	FLinearColor TextColor = FLinearColor(0.95f, 0.85f, 0.6f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Dark")
	int32 FontSize = 18;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Dark")
	float Padding = 16.f;

	/** Menu font: full object path of a composite UFont (Package.Name, M2-TECH-19). Null or not loaded = engine font. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Dark")
	TSoftObjectPtr<UObject> Font;

	/** Menu panel and rows (ISA-82). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Dark")
	FKCUIPanelStyle Menu;

	/** Icon table (M2-TECH-19). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Dark")
	FKCUIIconSet Icons;
};

/** Start menu and its confirm step. */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCUIThemeLight
{
	GENERATED_BODY()

	/** Light look from 05-start-menu.png: cream panel, brown outlined rows, selected = orange outline + subtitle. */
	FKCUIThemeLight()
	{
		const FLinearColor Orange(0.93f, 0.45f, 0.1f, 1.f);
		const FLinearColor Brown(0.22f, 0.12f, 0.06f, 1.f);
		Menu.Fill = FLinearColor(0.93f, 0.85f, 0.68f, 1.f);
		Menu.BorderColor = Brown;
		Menu.TitleColor = Brown;
		Menu.RowNormal.OutlineColor = FLinearColor(0.22f, 0.12f, 0.06f, 0.5f);
		Menu.RowNormal.OutlineWidth = 1.f;
		Menu.RowNormal.TextColor = Brown;
		Menu.RowSelected.Fill = FLinearColor(0.93f, 0.45f, 0.1f, 0.12f);
		Menu.RowSelected.OutlineColor = Orange;
		Menu.RowSelected.TextColor = Brown;
		Menu.RowDisabled.OutlineColor = FLinearColor(0.22f, 0.12f, 0.06f, 0.2f);
		Menu.RowDisabled.OutlineWidth = 1.f;
		Menu.RowDisabled.TextColor = FLinearColor(0.22f, 0.12f, 0.06f, 0.4f);
	}

	/** Menu panel and rows (ISA-82). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Light")
	FKCUIPanelStyle Menu;

	/** Icon table (M2-TECH-19). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Light")
	FKCUIIconSet Icons;

	/** Shown when the backdrop texture is missing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Light")
	FLinearColor BackgroundColor = FLinearColor(0.93f, 0.85f, 0.68f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Light")
	FLinearColor TextColor = FLinearColor(0.22f, 0.12f, 0.06f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Light")
	FLinearColor HighlightBarColor = FLinearColor(0.93f, 0.45f, 0.1f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Light")
	FLinearColor HighlightTextColor = FLinearColor(1.f, 0.97f, 0.9f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Light")
	int32 SubtitleFontSize = 14;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Light")
	int32 EntryFontSize = 22;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Light")
	int32 TitleFontSize = 56;

	/** Menu font: full object path of a composite UFont (Package.Name, M2-TECH-19). Null or not loaded = engine font. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Light")
	TSoftObjectPtr<UObject> Font;

	/** Top-left of the entry list, in viewport fractions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Light")
	FVector2D ListPosition = FVector2D(0.08f, 0.4f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Light")
	float ListSpacing = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Light")
	FLinearColor KeyChipOutlineColor = FLinearColor(0.22f, 0.12f, 0.06f, 1.f);
};

/** Interact prompt geometry and blocked colour (M2-TECH-17 d). Other colours come from FKCUIThemeDark; sizes are slate units.
 *  Defaults follow ui_context_interactions.webp: thin amber corner brackets, small dot, grey when blocked. */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCUIPromptTheme
{
	GENERATED_BODY()

	/** Focus ring box around the target. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prompt")
	FVector2D RingSize = FVector2D(96.f, 96.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prompt", meta = (ClampMin = "1.0"))
	float RingThickness = 3.f;

	/** Length of each bracket arm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prompt", meta = (ClampMin = "1.0"))
	float RingCornerLength = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prompt", meta = (ClampMin = "1.0"))
	float DotSize = 8.f;

	/** Placeholder icon square (DEC-0013: real icons are Isaac's). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prompt", meta = (ClampMin = "1.0"))
	float IconSize = 28.f;

	/** Multiplies icon, key chip, font sizes, paddings, ring and dot sizes (Isaac 14 Oct, DEC-0045: smaller prompt). Not BottomMargin or ScreenAnchor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prompt", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float ContentScale = 0.8f;

	/** Ring, dot, chip, icon and text colour when the action is blocked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prompt")
	FLinearColor BlockedColor = FLinearColor(0.45f, 0.43f, 0.4f, 1.f);

	/** Keeps the ring centre this far inside the viewport when the target is off screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prompt", meta = (ClampMin = "0.0"))
	float ScreenMargin = 64.f;

	/** Where the label group pins, as a fraction of the viewport (0.5, 1.0 = bottom centre; ISA-82, DEC-0025). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prompt")
	FVector2D ScreenAnchor = FVector2D(0.5, 1.0);

	/** Pixels the label group sits above the anchor (subtracted from Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prompt", meta = (ClampMin = "0.0"))
	float BottomMargin = 180.f;

	/** Extra pixel offset added to the anchor point. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prompt")
	FVector2D AnchorOffset = FVector2D::ZeroVector;
};

/** Toast stack numbers (M2-TECH-18 a, GDD_Integrator HUD table). Rules and widget read these, never a literal.
 *  Accents follow ui_notifications.webp: warm for good news, muted for bad; a toast never decides anything. */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCUIToastTuning
{
	GENERATED_BODY()

	/** Seconds each visible toast stays on screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Toast", meta = (ClampMin = "0.1"))
	float ToastDurationSeconds = 4.f;

	/** Toasts shown at once; the rest queue (never dropped). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Toast", meta = (ClampMin = "1"))
	int32 MaxVisibleToasts = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Toast", meta = (ClampMin = "1.0"))
	float ToastWidth = 360.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Toast", meta = (ClampMin = "0.0"))
	float ToastSpacing = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Toast", meta = (ClampMin = "0.0"))
	float ToastScreenMargin = 24.f;

	/** Placeholder icon square (DEC-0013: real icons are Isaac's). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Toast", meta = (ClampMin = "1.0"))
	float IconSize = 32.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Toast")
	FLinearColor AcceptedAccent = FLinearColor(0.95f, 0.65f, 0.15f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Toast")
	FLinearColor DeliverySuccessAccent = FLinearColor(0.45f, 0.75f, 0.35f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Toast")
	FLinearColor DeliveryLateAccent = FLinearColor(0.9f, 0.55f, 0.15f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Toast")
	FLinearColor DeliveryFailedAccent = FLinearColor(0.8f, 0.25f, 0.2f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Toast")
	FLinearColor StandingChangedAccent = FLinearColor(0.55f, 0.45f, 0.8f, 1.f);
};

/** Dim layer under in-game menus (DEC-0039 point 3): a quarter opacity over the frozen game frame. Start menu has none. */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCUIOverlay
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Overlay", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DimOpacity = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Overlay")
	FLinearColor DimColor = FLinearColor(0.f, 0.f, 0.f, 1.f);

	/** Blur of whatever is behind the menu. Only the layer behind is blurred, so menu text and icons stay sharp. 0 = no blur. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Overlay", meta = (ClampMin = "0.0"))
	float BlurStrength = 12.f;
};

namespace KCUIOverlay
{
	/** DimColor with alpha = DimOpacity clamped to 0..1. */
	inline FLinearColor ResolveDimColor(const FKCUIOverlay& In)
	{
		FLinearColor C = In.DimColor;
		C.A = FMath::Clamp(In.DimOpacity, 0.f, 1.f);
		return C;
	}
}

enum class EKCUIFontChoice : uint8 { Custom, Default };

namespace KCUIFont
{
	/** Theme font if it loaded, engine font otherwise (a missing asset never blanks the UI). */
	inline EKCUIFontChoice Choose(bool bLoaded) { return bLoaded ? EKCUIFontChoice::Custom : EKCUIFontChoice::Default; }
}

/** Resolved look of one row. */
using FKCMenuRowStyle = FKCUIRowStyle;

namespace KCUIMenuStyle
{
	/** Disabled wins over selected (a greyed entry can hold the cursor but never looks active). */
	inline FKCMenuRowStyle ResolveRowStyle(const FKCUIPanelStyle& Menu, bool bSelected, bool bEnabled)
	{
		if (!bEnabled) { return Menu.RowDisabled; }
		return bSelected ? Menu.RowSelected : Menu.RowNormal;
	}
	inline FKCMenuRowStyle ResolveRowStyle(const FKCUIThemeDark& T, bool bSelected, bool bEnabled) { return ResolveRowStyle(T.Menu, bSelected, bEnabled); }
	inline FKCMenuRowStyle ResolveRowStyle(const FKCUIThemeLight& T, bool bSelected, bool bEnabled) { return ResolveRowStyle(T.Menu, bSelected, bEnabled); }
}
