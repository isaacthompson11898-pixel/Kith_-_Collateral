#include "KC/KCWardLogic.h"

#include <algorithm>

namespace kc_ward
{
	FMorpheusPoint ToMorpheus(double UnrealX, double UnrealY, double UnrealZ)
	{
		FMorpheusPoint Point;
		Point.X = UnrealY / 100.0;
		Point.Y = UnrealX / 100.0;
		Point.Z = UnrealZ / 100.0;
		return Point;
	}

	void FromMorpheus(const FMorpheusPoint& Point, double& OutUnrealX, double& OutUnrealY, double& OutUnrealZ)
	{
		OutUnrealX = Point.Y * 100.0;
		OutUnrealY = Point.X * 100.0;
		OutUnrealZ = Point.Z * 100.0;
	}

	morpheus::WardId FindByCode(const morpheus::World& World, const std::string& Code)
	{
		for (const morpheus::Ward& Ward : World.wards)
		{
			if (Ward.code == Code)
			{
				return Ward.id;
			}
		}
		return morpheus::kNone;
	}

	morpheus::WardId ResolveVolumeWard(const morpheus::World& World, morpheus::District Level, const std::string& Code)
	{
		if (!Code.empty())
		{
			const morpheus::WardId Named = FindByCode(World, Code);
			if (Named != morpheus::kNone && World.wards[size_t(Named)].level == Level)
			{
				return Named;
			}
		}
		morpheus::WardId Best = morpheus::kNone;
		for (const morpheus::Ward& Ward : World.wards)
		{
			if (Ward.level == Level && Ward.populated && (Best == morpheus::kNone || Ward.buildings > World.wards[size_t(Best)].buildings))
			{
				Best = Ward.id;
			}
		}
		return Best;
	}

	std::string MemoryLine(const morpheus::World& World, morpheus::PersonaId Id)
	{
		const morpheus::Persona* Person = World.P(Id);
		if (!Person)
		{
			return std::string();
		}
		// Newest first: what they'd bring up is the last time Ren mattered to them.
		for (auto It = Person->memories.rbegin(); It != Person->memories.rend(); ++It)
		{
			if (It->subject != morpheus::kRen)
			{
				continue;
			}
			switch (It->kind)
			{
			case morpheus::MemoryKind::ScannedByRen: return "You scanned me in the street.";
			case morpheus::MemoryKind::QuestionedByRen: return "You asked me questions.";
			case morpheus::MemoryKind::HurtByRen: return "You hurt me. I haven't forgotten.";
			case morpheus::MemoryKind::HelpedByRen: return "You helped me out once.";
			case morpheus::MemoryKind::SawRenWork: return "I saw you take someone in.";
			case morpheus::MemoryKind::WasReleasedByRen: return "You let me go.";
			default: break;
			}
		}
		return std::string();
	}

	FReadout ReadoutFor(const morpheus::Simulation& Sim, morpheus::WardId Ward, uint32_t Slot)
	{
		const morpheus::World& World = Sim.GetWorld();
		const morpheus::CrowdMember Member = Sim.CrowdAt(Ward, Slot);
		FReadout Out;
		Out.Title = Member.scanLabel;
		Out.Tint = int32_t(Member.look.coatColour);
		const morpheus::Persona* Person = World.P(Member.promoted);
		// A faded resident is back in the crowd: they look and scan like anyone else until met again.
		if (!Person || !Person->AtLarge())
		{
			return Out;
		}
		Out.bKnown = true;
		Out.Persona = Person->id;
		Out.Title = Person->name;
		const morpheus::Ward* Home = World.W(Person->ward);
		Out.Detail = std::string(morpheus::ToString(Person->job)) + (Home ? ", " + morpheus::WardName(*Home) : std::string());
		Out.Memory = MemoryLine(World, Person->id);
		Out.Tint = int32_t(Person->look.coatColour);
		return Out;
	}

	void SlotSpot(const std::string& WardCode, uint32_t Slot, uint32_t Try, double HalfX, double HalfY, double& OutX, double& OutY)
	{
		// FNV-1a over the code, then two splitmix steps: stable on every compiler, unlike std::hash.
		uint64_t Hash = 1469598103934665603ULL;
		for (const char C : WardCode)
		{
			Hash = (Hash ^ uint64_t(uint8_t(C))) * 1099511628211ULL;
		}
		Hash ^= (uint64_t(Slot) << 32) ^ uint64_t(Try);
		auto Next = [&Hash]()
		{
			Hash += 0x9e3779b97f4a7c15ULL;
			uint64_t Z = Hash;
			Z = (Z ^ (Z >> 30)) * 0xbf58476d1ce4e5b9ULL;
			Z = (Z ^ (Z >> 27)) * 0x94d049bb133111ebULL;
			Z ^= Z >> 31;
			return double(Z >> 11) / double(1ULL << 53);
		};
		OutX = (Next() * 2.0 - 1.0) * HalfX;
		OutY = (Next() * 2.0 - 1.0) * HalfY;
	}
}
