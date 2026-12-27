#pragma once

// Ward rules the Unreal side needs, with no engine types, so they build and test outside Unreal as well
// (Morpheus/STREAMING.md build order step 3). The actors and the subsystem only convert to and from these.
#ifdef THIRD_PARTY_INCLUDES_START
THIRD_PARTY_INCLUDES_START  // Morpheus keeps its own warning settings inside Unreal
#endif
#include "morpheus/Simulation.h"
#include "morpheus/Wards.h"
#ifdef THIRD_PARTY_INCLUDES_END
THIRD_PARTY_INCLUDES_END
#endif

#include <cstdint>
#include <string>

namespace kc_ward
{
	/** A point in Morpheus space: metres, +X east, +Y north, +Z up. */
	struct FMorpheusPoint
	{
		double X = 0.0;
		double Y = 0.0;
		double Z = 0.0;
	};

	/**
	 * Unreal is centimetres with +X forward, +Y right, +Z up. The game's north is +X (up in the editor's top view),
	 * which makes east +Y. Ward segments (N, NE ...) are named in that frame.
	 */
	FMorpheusPoint ToMorpheus(double UnrealX, double UnrealY, double UnrealZ);
	void FromMorpheus(const FMorpheusPoint& Point, double& OutUnrealX, double& OutUnrealY, double& OutUnrealZ);

	/** A ward by its code ("FND-Q1-N-HOUSING_STACK-MID"), or kNone. */
	morpheus::WardId FindByCode(const morpheus::World& World, const std::string& Code);

	/**
	 * The ward a level-design volume stands for (STREAMING.md decision 9: level design can set any single ward).
	 * Its code if it names a ward of that level; otherwise the level's densest populated ward, so a greybox
	 * dropped anywhere still has residents to promote into. kNone if the level has no wards.
	 */
	morpheus::WardId ResolveVolumeWard(const morpheus::World& World, morpheus::District Level, const std::string& Code);

	/** What the visor shows for someone in a ward's crowd (STREAMING.md 4.5). */
	struct FReadout
	{
		/** A promoted resident who is at large: on Ren's Known faces list. */
		bool bKnown = false;
		morpheus::PersonaId Persona = morpheus::kNone;
		/** "dock hand, no record" before promotion; the resident's name after. */
		std::string Title;
		/** Empty before promotion; "labourer, the Core, Lower Mine Works" after. */
		std::string Detail;
		/** Empty before promotion; the one line they remember of Ren after. */
		std::string Memory;
		/** Coat colour, 0 to 6, so the same person wears the same colour every visit. */
		int32_t Tint = 0;
	};
	FReadout ReadoutFor(const morpheus::Simulation& Sim, morpheus::WardId Ward, uint32_t Slot);

	/** The latest thing a resident remembers of Ren, as they'd put it. Empty if they don't remember him. */
	std::string MemoryLine(const morpheus::World& World, morpheus::PersonaId Id);

	/**
	 * Where crowd slot Slot first stands inside a volume of half-size HalfX by HalfY (cm, the volume's local XY).
	 * The same ward, slot and try always give the same spot. Try moves on to another spot when one is blocked.
	 */
	void SlotSpot(const std::string& WardCode, uint32_t Slot, uint32_t Try, double HalfX, double HalfY, double& OutX, double& OutY);
}
