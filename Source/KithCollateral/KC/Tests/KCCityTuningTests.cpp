#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "KC/KCCityStreamer.h"
#include "KC/KCCityTuning.h"
#include "KC/KCDayNight.h"
#include "KC/KCTrafficDirector.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCCityTuningTest, "KithCollateral.Tuning.City",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCCityTuningTest::RunTest(const FString& Parameters)
{
	// Every field is a real setting (same name and type) on one of the actors it tunes: no typo goes unnoticed.
	TArray<FString> Orphans;
	for (TFieldIterator<FProperty> It(UKCCityTuning::StaticClass(), EFieldIteratorFlags::ExcludeSuper); It; ++It)
	{
		bool bFound = false;
		for (const UClass* Actor : { AKCCityStreamer::StaticClass(), AKCTrafficDirector::StaticClass(), AKCDayNight::StaticClass() })
		{
			const FProperty* Match = Actor->FindPropertyByName(It->GetFName());
			bFound |= Match && Match->SameType(*It);
		}
		if (!bFound)
		{
			Orphans.Add(It->GetName());
		}
	}
	TestEqual(FString::Printf(TEXT("fields with no matching actor setting: %s"), *FString::Join(Orphans, TEXT(", "))), Orphans.Num(), 0);

	// A new asset starts from the actors' defaults.
	UKCCityTuning* Tuning = NewObject<UKCCityTuning>();
	TestEqual(TEXT("streamer default carried"), Tuning->SkyCarSpacing, GetDefault<AKCCityStreamer>()->SkyCarSpacing);
	TestEqual(TEXT("zoning carried"), Tuning->Zoning.MainStreetSpacing, GetDefault<AKCCityStreamer>()->Zoning.MainStreetSpacing);
	TestEqual(TEXT("traffic default carried"), Tuning->SkywayShare, GetDefault<AKCTrafficDirector>()->SkywayShare);
	TestEqual(TEXT("day-night default carried"), Tuning->DayLengthMinutes, GetDefault<AKCDayNight>()->DayLengthMinutes);

	// Applying it sets the actors' settings, lists and structs included.
	Tuning->SkyCarSpacing = 12345.f;
	Tuning->SkySignHeights = { 111.f, 222.f };
	Tuning->Zoning.MainStreetSpacing = 77777.f;
	Tuning->SkywayShare = 0.33f;
	Tuning->DayLengthMinutes = 9.f;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	AKCCityStreamer* Streamer = World->SpawnActor<AKCCityStreamer>();
	AKCTrafficDirector* Traffic = World->SpawnActor<AKCTrafficDirector>();
	AKCDayNight* DayNight = World->SpawnActor<AKCDayNight>();
	const int32 Set = Tuning->ApplyTo(Streamer);
	Tuning->ApplyTo(Traffic);
	Tuning->ApplyTo(DayNight);
	AddInfo(FString::Printf(TEXT("streamer settings set from the asset: %d"), Set));
	TestTrue(TEXT("most of the asset tunes the streamer"), Set > 60);
	TestEqual(TEXT("number applied"), Streamer->SkyCarSpacing, 12345.f);
	TestTrue(TEXT("list applied"), Streamer->SkySignHeights == TArray<float>({ 111.f, 222.f }));
	TestEqual(TEXT("struct applied"), Streamer->Zoning.MainStreetSpacing, 77777.f);
	TestEqual(TEXT("traffic applied"), Traffic->SkywayShare, 0.33f);
	TestEqual(TEXT("day-night applied"), DayNight->DayLengthMinutes, 9.f);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
