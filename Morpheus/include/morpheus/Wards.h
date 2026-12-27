#pragma once
// Morpheus Wards: each level's postcode, the crowd that fills it, and promotion out of that crowd
// (STREAMING.md). The game streams buildings; Morpheus decides who lives where.
//
//   Ring  ->  Segment  ->  Ward type  ->  Band        code FND-Q2-NE-MARKET-LOW
//                                                     name "Ward 2 Northeast, Lower Market"
//
// The grid builder here is the editor tool's logic in portable C++: the game hands it each level's
// bounds and building positions; headless runs hand it a stand-in city. Both get the same wards.
#include "morpheus/World.h"

#include <string>
#include <utility>
#include <vector>

namespace morpheus {

/** A level map's bounds. The ward rings are drawn around its geometric centre. Units are metres;
 *  +Y is north, +X is east, +Z is up (the game converts from its own axes). */
struct LevelBounds {
    District level = District::Foundation;
    double minX = 0, maxX = 0, minY = 0, maxY = 0, minZ = 0, maxZ = 0;
};

/** One streamed building: where it stands and what it is for (a ward type tag, e.g. "market"). */
struct BuildingInfo {
    District level = District::Foundation;
    double x = 0, y = 0, z = 0;
    std::string tag;
};

/** Build the wards for these levels from their buildings (STREAMING.md 2.2):
 *  ring = distance / ward_ring_width_m; segment = compass direction; band = height third;
 *  type = the most common valid tag; each segment is outskirts past its last ring with a building
 *  density (buildings per ground area, clipped to the level's bounds) of at least ward_outskirts_frac
 *  of the level's median. Ids, codes, neighbours, crowd scale and the populated set are all filled in.
 *  frames, if given, gets each level's frame for WardAt. Deterministic for the same input. */
std::vector<Ward> BuildWardGrid(const Tuning& t, const std::vector<LevelBounds>& levels,
                                const std::vector<BuildingInfo>& buildings, std::vector<WardFrame>* frames = nullptr);

/** The ward a point on a level is in, by the same rules the grid was built with (kNone if the grid has no
 *  ward there). A band with no buildings in it falls back to the nearest band of the same ring segment,
 *  so a player on an empty roof still stands in a ward. */
WardId WardAt(const World& w, District level, double x, double y, double z);

/** A stand-in city for headless runs: bounds and buildings per level, densest at the centre. */
void StandInCity(const Tuning& t, uint64_t seed, std::vector<LevelBounds>* levels, std::vector<BuildingInfo>* buildings);

/** The ward types each level is built from (STREAMING.md 2.6). */
const std::vector<std::string>& WardTypes(District level);

/** "Ward 2 Northeast, Lower Market", "the Core, Upper Office Towers", "the Southwest Outskirts". */
std::string WardName(const Ward& w);
/** For dialogue fill-ins: "the lower market in Ward 2 Northeast", "the southwest outskirts". */
std::string WardPhrase(const Ward& w);

/** The generated character mix of a ward: job weights from its type, ring and band (STREAMING.md 2.5). */
std::vector<std::pair<Occupation, int>> CrowdMix(const World& w, WardId ward);

/** A crowd member, as the game spawns them: the same ward and slot always give the same person. */
struct CrowdMember {
    WardId ward = kNone;
    uint32_t slot = 0;
    uint64_t key = 0;
    Occupation job = Occupation::Labourer;
    int age = 30;
    Traits traits;
    Appearance look;
    /** What a scan shows before promotion (STREAMING.md 4.5): "dock hand, no record". */
    std::string scanLabel;
    /** Already promoted: the game shows this persona instead (kNone if still crowd). */
    PersonaId promoted = kNone;
};

struct PromoteResult {
    bool ok = false;
    PersonaId id = kNone;
    bool known = false;      // this crowd member was promoted before (revived if they had faded)
    std::string error;       // no_such_ward, crowd_only_ward, ward_budget, pool_empty
    EventId event = kNone;   // the Promoted event, or the anonymous CrowdIncident when refused
};

} // namespace morpheus
