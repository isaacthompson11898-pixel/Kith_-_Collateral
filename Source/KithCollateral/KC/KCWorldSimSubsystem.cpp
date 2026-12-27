#include "KC/KCWorldSimSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "KC/KCWardLogic.h"

namespace
{
	// shortcut: a fixed first seed until the world is saved and loaded (Morpheus/PLAN.md D4).
	constexpr int64 DefaultSeed = 7;

	FString ToFString(const std::string& Text)
	{
		return FString(UTF8_TO_TCHAR(Text.c_str()));
	}

	morpheus::District ToDistrict(EKCLevel Level)
	{
		// Same order as morpheus::District, bottom of the city to the top.
		return morpheus::District(uint8(Level));
	}

	morpheus::Interaction ToInteraction(EKCInteraction Why)
	{
		switch (Why)
		{
		case EKCInteraction::Questioned: return morpheus::Interaction::Questioned;
		case EKCInteraction::Violence: return morpheus::Interaction::Violence;
		case EKCInteraction::Helped: return morpheus::Interaction::Helped;
		case EKCInteraction::Witnessed: return morpheus::Interaction::Witnessed;
		default: return morpheus::Interaction::Scanned;
		}
	}

	FKCCrowdReadout ToView(const kc_ward::FReadout& In)
	{
		FKCCrowdReadout Out;
		Out.bKnown = In.bKnown;
		Out.Title = ToFString(In.Title);
		Out.Detail = ToFString(In.Detail);
		Out.Memory = ToFString(In.Memory);
		Out.Tint = In.Tint;
		return Out;
	}
}

void UKCWorldSimSubsystem::FSimDeleter::operator()(morpheus::Simulation* InSim) const
{
	delete InSim;
}

void UKCWorldSimSubsystem::Deinitialize()
{
	SimInstance.Reset();
	Super::Deinitialize();
}

morpheus::Simulation& UKCWorldSimSubsystem::Sim() const
{
	if (!SimInstance)
	{
		SimInstance.Reset(new morpheus::Simulation(uint64(DefaultSeed)));
	}
	return *SimInstance;
}

void UKCWorldSimSubsystem::StartNewWorld(int64 Seed)
{
	SimInstance.Reset(new morpheus::Simulation(uint64(Seed)));
}

void UKCWorldSimSubsystem::AdvanceDays(int32 Days)
{
	Sim().AdvanceDays(FMath::Max(0, Days));
}

FKCWardView UKCWorldSimSubsystem::GetWard(int32 WardId) const
{
	FKCWardView View;
	const morpheus::Simulation& S = Sim();
	const morpheus::Ward* Ward = S.GetWorld().W(WardId);
	if (!Ward)
	{
		return View;
	}
	View.Id = Ward->id;
	View.Code = ToFString(Ward->code);
	View.Name = ToFString(morpheus::WardName(*Ward));
	View.Level = EKCLevel(uint8(Ward->level));
	View.bPopulated = Ward->populated;
	View.bOutskirts = Ward->outskirts;
	View.CrowdScale = Ward->crowdScale;
	View.Residents = int32(S.WardResidents(Ward->id).size());
	return View;
}

FKCWardView UKCWorldSimSubsystem::GetWardAt(EKCLevel Level, const FVector& WorldLocation) const
{
	const kc_ward::FMorpheusPoint P = kc_ward::ToMorpheus(WorldLocation.X, WorldLocation.Y, WorldLocation.Z);
	return GetWard(Sim().WardAt(ToDistrict(Level), P.X, P.Y, P.Z));
}

FKCWardView UKCWorldSimSubsystem::ResolveWardVolume(EKCLevel Level, const FString& WardCode) const
{
	return GetWard(kc_ward::ResolveVolumeWard(Sim().GetWorld(), ToDistrict(Level), TCHAR_TO_UTF8(*WardCode)));
}

FKCCrowdReadout UKCWorldSimSubsystem::GetCrowdReadout(int32 WardId, int32 Slot) const
{
	return ToView(kc_ward::ReadoutFor(Sim(), WardId, uint32(FMath::Max(0, Slot))));
}

FKCPromoteResult UKCWorldSimSubsystem::Interact(int32 WardId, int32 Slot, EKCInteraction Why)
{
	FKCPromoteResult Result;
	const uint32 SlotIndex = uint32(FMath::Max(0, Slot));
	const morpheus::PromoteResult R = Sim().Promote(WardId, SlotIndex, ToInteraction(Why));
	Result.bPromoted = R.ok;
	Result.bKnownBefore = R.known;
	Result.Refused = ToFString(R.error);
	Result.Readout = GetCrowdReadout(WardId, Slot);
	return Result;
}

int32 UKCWorldSimSubsystem::GetPromotionsLeft() const
{
	return Sim().GetWorld().promotionsPool;
}

TArray<FKCCrowdReadout> UKCWorldSimSubsystem::GetKnownFaces() const
{
	TArray<FKCCrowdReadout> Out;
	const morpheus::World& W = Sim().GetWorld();
	for (const morpheus::Persona& Person : W.personas)
	{
		if (!Person.promoted || !Person.AtLarge())
		{
			continue;
		}
		FKCCrowdReadout View;
		View.bKnown = true;
		View.Title = ToFString(Person.name);
		const morpheus::Ward* Home = W.W(Person.ward);
		View.Detail = ToFString(std::string(morpheus::ToString(Person.job)) + (Home ? ", " + morpheus::WardName(*Home) : std::string()));
		View.Memory = ToFString(kc_ward::MemoryLine(W, Person.id));
		View.Tint = int32(Person.look.coatColour);
		Out.Add(View);
	}
	return Out;
}

TArray<FString> UKCWorldSimSubsystem::DescribeWards(EKCLevel Level) const
{
	TArray<FString> Lines;
	const morpheus::Simulation& S = Sim();
	for (const morpheus::Ward& Ward : S.GetWorld().wards)
	{
		if (Ward.level != ToDistrict(Level))
		{
			continue;
		}
		Lines.Add(FString::Printf(TEXT("%-30s %-44s %5d buildings  %s"), *ToFString(Ward.code), *ToFString(morpheus::WardName(Ward)), Ward.buildings,
			Ward.populated ? *FString::Printf(TEXT("%d residents"), int32(S.WardResidents(Ward.id).size())) : TEXT("crowd only")));
	}
	return Lines;
}

#if !UE_BUILD_SHIPPING
namespace
{
	UKCWorldSimSubsystem* SubsystemOf(UWorld* World)
	{
		UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
		return Game ? Game->GetSubsystem<UKCWorldSimSubsystem>() : nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs NewWorldCommand(TEXT("KC.World.New"), TEXT("KC.World.New [seed]: start a new Morpheus world"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UKCWorldSimSubsystem* Sub = SubsystemOf(World))
			{
				const int64 Seed = Args.Num() > 0 ? FCString::Atoi64(*Args[0]) : DefaultSeed;
				Sub->StartNewWorld(Seed);
				UE_LOG(LogTemp, Display, TEXT("Morpheus: new world, seed %lld"), Seed);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs AdvanceCommand(TEXT("KC.World.Advance"), TEXT("KC.World.Advance [days]: move the Morpheus world on"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UKCWorldSimSubsystem* Sub = SubsystemOf(World))
			{
				const int32 Days = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1;
				Sub->AdvanceDays(Days);
				UE_LOG(LogTemp, Display, TEXT("Morpheus: advanced %d day(s); %d promotions left"), Days, Sub->GetPromotionsLeft());
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs WardsCommand(TEXT("KC.Ward.List"), TEXT("KC.Ward.List [level 0-4]: every ward of a level"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UKCWorldSimSubsystem* Sub = SubsystemOf(World))
			{
				const EKCLevel Level = EKCLevel(FMath::Clamp(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0, 0, 4));
				for (const FString& Line : Sub->DescribeWards(Level))
				{
					UE_LOG(LogTemp, Display, TEXT("%s"), *Line);
				}
			}
		}));

	FAutoConsoleCommandWithWorld KnownCommand(TEXT("KC.Ward.Known"), TEXT("KC.Ward.Known: Ren's Known faces"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UKCWorldSimSubsystem* Sub = SubsystemOf(World))
			{
				for (const FKCCrowdReadout& Face : Sub->GetKnownFaces())
				{
					UE_LOG(LogTemp, Display, TEXT("%s (%s): %s"), *Face.Title, *Face.Detail, *Face.Memory);
				}
			}
		}));
}
#endif
