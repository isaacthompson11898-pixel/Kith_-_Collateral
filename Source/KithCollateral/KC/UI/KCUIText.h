// Kith & Collateral - UI text resolver (M2-TECH-16 b, DEC-0012: no English or digits in code, keys only).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Internationalization/Text.h"
#include "KC/UI/KCUITextRow.h"

class KITHCOLLATERAL_API FKCUIText
{
public:
	/** Key + named args -> text from DT_UIText. Missing table, key or empty text returns the key itself. */
	static FText Resolve(const TSoftObjectPtr<UDataTable>& Table, FName Key, const FFormatNamedArguments& Args = FFormatNamedArguments());

	/** Row text with no args, or Fallback when the table, row or text is missing (C-M2-0251: hub names). */
	static FText ResolveOr(const TSoftObjectPtr<UDataTable>& Table, FName Key, const FText& Fallback);

	/** Same rule over an in-memory table (tests, no asset). */
	static FText Resolve(const TMap<FName, FKCUITextRow>& Rows, FName Key, const FFormatNamedArguments& Args = FFormatNamedArguments());
};
