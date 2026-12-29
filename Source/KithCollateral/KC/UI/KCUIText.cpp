#include "KC/UI/KCUIText.h"

namespace
{
	FText FormatRow(const FKCUITextRow* Row, FName Key, const FFormatNamedArguments& Args)
	{
		// Missing key falls back to the key so a gap in the table is visible, never a crash.
		if (!Row || Row->text.IsEmpty())
		{
			return FText::FromName(Key);
		}
		return Args.Num() > 0 ? FText::Format(Row->text, Args) : Row->text;
	}
}

FText FKCUIText::Resolve(const TSoftObjectPtr<UDataTable>& Table, FName Key, const FFormatNamedArguments& Args)
{
	// Same soft-ref LoadSynchronous pattern as the content reload pattern.
	const UDataTable* Loaded = Table.LoadSynchronous();
	const FKCUITextRow* Row = Loaded ? Loaded->FindRow<FKCUITextRow>(Key, TEXT("KC.UIText"), false) : nullptr;
	return FormatRow(Row, Key, Args);
}

FText FKCUIText::Resolve(const TMap<FName, FKCUITextRow>& Rows, FName Key, const FFormatNamedArguments& Args)
{
	return FormatRow(Rows.Find(Key), Key, Args);
}

FText FKCUIText::ResolveOr(const TSoftObjectPtr<UDataTable>& Table, FName Key, const FText& Fallback)
{
	const UDataTable* Loaded = Table.LoadSynchronous();
	const FKCUITextRow* Row = Loaded ? Loaded->FindRow<FKCUITextRow>(Key, TEXT("KC.UIText"), false) : nullptr;
	return (Row && !Row->text.IsEmpty()) ? Row->text : Fallback;
}
