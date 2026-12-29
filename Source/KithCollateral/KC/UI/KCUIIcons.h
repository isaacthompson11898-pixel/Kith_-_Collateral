// Kith & Collateral - UI icon table. Ids are connection keys: rename freely, add a path when the art exists.
#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "UObject/SoftObjectPath.h"
#include "KCUIIcons.generated.h"

USTRUCT(BlueprintType)
struct KITHCOLLATERAL_API FKCUIIconSet
{
	GENERATED_BODY()

	/** Icon id -> full object path. Empty until art is imported, so rows keep their plain look. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Icons")
	TMap<FName, FSoftObjectPath> Icons;

	/** Loaded texture, or null when the id has no path or the object does not load. */
	UTexture2D* Find(FName Id) const
	{
		const FSoftObjectPath* Path = Icons.Find(Id);
		return Path ? Cast<UTexture2D>(Path->TryLoad()) : nullptr;
	}
};
