#include "KC/KCCityTuning.h"

#include "KC/KCDayNight.h"
#include "KC/KCTrafficDirector.h"

namespace
{
	/** Copies each of Fields (this class's own properties) between From and To where To has the same name and type. */
	int32 CopyMatching(const UClass* Fields, const UObject* From, UObject* To, bool bFieldsOnFrom)
	{
		int32 Copied = 0;
		for (TFieldIterator<FProperty> It(Fields, EFieldIteratorFlags::ExcludeSuper); It; ++It)
		{
			const UObject* Other = bFieldsOnFrom ? To : From;
			const FProperty* Match = Other->GetClass()->FindPropertyByName(It->GetFName());
			if (!Match || !Match->SameType(*It))
			{
				continue;
			}
			const FProperty* Src = bFieldsOnFrom ? *It : Match;
			const FProperty* Dst = bFieldsOnFrom ? Match : *It;
			Dst->CopyCompleteValue(Dst->ContainerPtrToValuePtr<void>(To), Src->ContainerPtrToValuePtr<void>(From));
			++Copied;
		}
		return Copied;
	}
}

int32 UKCCityTuning::ApplyTo(UObject* Target) const
{
	return Target ? CopyMatching(UKCCityTuning::StaticClass(), this, Target, true) : 0;
}

int32 UKCCityTuning::CopyFrom(const UObject* Source)
{
	return Source ? CopyMatching(UKCCityTuning::StaticClass(), Source, this, false) : 0;
}

void UKCCityTuning::PostInitProperties()
{
	Super::PostInitProperties();
	// A new asset starts from the actors' defaults (a loaded one is then overwritten by its saved values).
	if (!HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		CopyFrom(GetDefault<AKCCityStreamer>());
		CopyFrom(GetDefault<AKCTrafficDirector>());
		CopyFrom(GetDefault<AKCDayNight>());
	}
}
