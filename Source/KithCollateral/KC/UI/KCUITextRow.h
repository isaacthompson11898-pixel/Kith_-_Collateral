// Kith & Collateral - DT_UIText row (M2-TECH-16 b). Field names are snake_case to match the CSV headers M2-TECH-15 adds.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "KCUITextRow.generated.h"

/** ui_text -> DT_UIText. Row name = key (e.g. menu.start.continue). */
USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCUITextRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UIText")
	FString key;

	/** Pattern with named placeholders in braces. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UIText")
	FText text;

	/** Documentation of the placeholders the text uses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UIText")
	FString placeholders;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UIText")
	FString context;

	/** True until the line is approved (DEC-0012). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UIText")
	bool provisional = true;
};
