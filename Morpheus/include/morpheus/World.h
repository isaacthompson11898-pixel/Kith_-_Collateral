#pragma once
// The authoritative world state. Every engine (economy, society, factions, events, director, bounties)
// reads and writes this one struct; none of them hold state of their own. That is what lets the
// UE layer save it, inspect it with KC.Dump, and replay it.
//
// Determinism: containers are vectors indexed by id, or std::map. Never unordered_map: its iteration
// order differs between standard libraries and would fork the world between MSVC and gcc.
#include "morpheus/Rng.h"
#include "morpheus/Tuning.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace morpheus {

using PersonaId = int32_t;
using FactionId = int32_t;
using EventId = int32_t;
using RumourId = int32_t;
using BountyId = int32_t;
using WardId = int32_t;
constexpr int32_t kNone = -1;
/** Ren is not a persona: the player is the world's one outside participant. */
constexpr PersonaId kRen = -2;

// ---------------------------------------------------------------------------------------------
// Places and goods
// ---------------------------------------------------------------------------------------------

/** Mirethe's city levels, bottom to top (GDD World). Index + 1 is the level number. */
enum class District : uint8_t { Foundation, Undertrack, Docks, HaloRow, Glasswater, Count };
constexpr int kDistricts = int(District::Count);

enum class Good : uint8_t { Food, Water, Meds, Parts, Chems, Count };
constexpr int kGoods = int(Good::Count);

struct DistrictState {
    District id = District::Foundation;
    std::array<double, kGoods> stock{};
    std::array<double, kGoods> price{};
    std::array<double, kGoods> basePrice{};
    /** The level's water purifier: the GDD-independent seed of the "facility fails" storyline. */
    double purifierCondition = 1.0;
    bool purifierOnline = true;
    PersonaId purifierSaboteur = kNone;
    EventId purifierFailureEvent = kNone;
    int backgroundPop = 0;
    double unrest = 0.0;  // 0..1, mean grievance of residents
    std::array<bool, kGoods> shortage{};
    EventId shortageEvent[kGoods] = {kNone, kNone, kNone, kNone, kNone};
};

// ---------------------------------------------------------------------------------------------
// People
// ---------------------------------------------------------------------------------------------

enum class Occupation : uint8_t {
    Labourer, Grower, WaterTech, Medic, Mechanic, Chemist, Merchant, Fence, Clerk, Hunter, Enforcer, Count
};

/** Faded: a promoted resident Ren stopped dealing with, gone back into the crowd (STREAMING.md 4.3). */
enum class LifeState : uint8_t { AtLarge, Captured, Dead, Fled, Faded };

/** The persona genome: fixed at birth, drives every decision. All 0..1. */
struct Traits {
    float boldness = 0.5f;
    float greed = 0.5f;
    float loyalty = 0.5f;
    float empathy = 0.5f;
    float temper = 0.5f;
    float sociability = 0.5f;
};

/** Description fragments (GDD Hunt: coat colour, headgear, gait, an implant, a companion).
 *  Index 0 of headgear, implant and companion means "none". Fairness rule: every brief carries at least
 *  one shape fragment (silhouette, headgear, gait, glow pattern), never colour alone. */
struct Appearance {
    uint8_t coatCut = 0;
    uint8_t coatColour = 0;
    uint8_t headgear = 0;
    uint8_t gait = 0;
    uint8_t implant = 0;
    uint8_t companion = 0;
};

enum class FragmentKind : uint8_t { CoatCut, CoatColour, Headgear, Gait, Implant, Companion };
struct Fragment {
    FragmentKind kind = FragmentKind::CoatCut;
    uint8_t value = 0;
    bool IsShape() const { return kind != FragmentKind::CoatColour; }
};

enum class TieKind : uint8_t { Family, Friend, Colleague, Rival, Creditor, Debtor, Obligation };

struct Tie {
    TieKind kind = TieKind::Friend;
    float affinity = 0.0f;  // -1 hate .. 1 love
};

enum class MemoryKind : uint8_t {
    WasRobbed, WasAssaulted, LostLovedOne, LovedOneTaken, WasHelped, FoundedFaction, JoinedFaction,
    WasReleasedByRen, LostJob, Moved,
    // Ren's meaningful interactions with someone in the crowd (STREAMING.md 4.1).
    ScannedByRen, QuestionedByRen, HurtByRen, HelpedByRen, SawRenWork
};

struct Memory {
    int shift = 0;
    MemoryKind kind = MemoryKind::WasHelped;
    int32_t subject = kNone;  // persona, or kRen
    float valence = 0.0f;
};

struct Belief {
    float fidelity = 1.0f;   // how close to the truth this persona's version is
    float intensity = 1.0f;  // how strongly it is told (exaggeration raises it)
    bool distorted = false;  // this persona's version is wrong
};

enum class GrievanceCause : uint8_t { None, Shortage, Debt, Faction, Hoarding };

struct Persona {
    PersonaId id = kNone;
    std::string name;
    int age = 30;
    District district = District::Foundation;
    Occupation job = Occupation::Labourer;
    FactionId faction = kNone;
    Traits traits;
    Appearance look;
    LifeState life = LifeState::AtLarge;

    double credits = 0.0;
    double hoard = 0.0;  // goods a merchant has pulled off the market during a shortage
    int hoardGood = -1;
    double debt = 0.0;  // owed to the Ledger
    int missedPayments = 0;

    float hunger = 0.0f;     // 0 fed .. 1 starving
    float grievance = 0.0f;  // 0..1
    GrievanceCause cause = GrievanceCause::None;
    int causeDetail = 0;  // the good for Shortage, the faction for Faction
    float grudgeRen = 0.0f;
    bool swornAgainstRen = false;

    /** Selective persistence: notable personas keep full memory and are saved with the world;
     *  the rest can be regenerated from the seed. Anyone Ren touches, any leader, any mark is notable. */
    bool notable = false;
    /** Story marks and the named cast: the simulation never kills, captures or exiles them. */
    bool protectedCanon = false;
    /** Escaped marks climb a tier and return with a new look (GDD Hunt, Failure). */
    int wantedTier = 0;
    int lastOffenceShift = -1000;

    /** Where in the level they live and work (STREAMING.md). Always a populated ward of `district`. */
    WardId ward = kNone;
    /** Came out of the crowd: the crowd member Ren dealt with, kept with the same look and type. */
    bool promoted = false;
    uint64_t crowdKey = 0;
    int lastRenContactShift = -100000;

    std::map<PersonaId, Tie> ties;
    std::vector<Memory> memories;
    std::map<RumourId, Belief> beliefs;

    bool AtLarge() const { return life == LifeState::AtLarge; }
};

// ---------------------------------------------------------------------------------------------
// Factions
// ---------------------------------------------------------------------------------------------

/** The faction genome (the "collective character" table in the Morpheus design). */
struct Faction {
    FactionId id = kNone;
    std::string name;
    std::string ideology;
    bool canonical = false;  // authored GDD organisation (Ledger, Hand, Ashgate, Union, Meridian, Enforcers)
    bool alive = true;
    District home = District::Foundation;
    GrievanceCause cause = GrievanceCause::None;  // what an emergent faction formed around
    int causeDetail = 0;

    float ambition = 0.5f;
    float aggression = 0.3f;
    float cohesion = 0.6f;
    float legitimacy = 0.5f;
    double wealth = 0.0;
    std::array<float, kDistricts> influence{};  // territory
    PersonaId leader = kNone;
    std::map<FactionId, float> relations;  // -1 enemy .. 1 ally
    float standingRen = 0.0f;              // GDD Standing track, per organisation

    int foundedShift = 0;
    EventId origin = kNone;
    FactionId splitFrom = kNone;
    int leaderlessSinceShift = -1;
    EventId leaderlessEvent = kNone;
    int zeroMemberDays = 0;
};

// ---------------------------------------------------------------------------------------------
// Wards (STREAMING.md section 2): each level's postcode. Rings around the map's centre, compass
// segments, a ward type and a height band. Past the last dense ring of a segment is its outskirts.
// ---------------------------------------------------------------------------------------------

enum class Segment : uint8_t { None, N, NE, E, SE, S, SW, W, NW };
enum class Band : uint8_t { Lower, Mid, Upper };
/** A meaningful interaction (STREAMING.md 4.1). Bumping and walking past are not one. */
enum class Interaction : uint8_t { Scanned, Questioned, Violence, Helped, Witnessed };

/** The frame one level's ward grid was drawn in: centre, height range, ring width, and the ring each
 *  compass segment turns to outskirts from (index by int(Segment)). Metres, +Y north, +X east. */
struct WardFrame {
    District level = District::Foundation;
    double cx = 0, cy = 0, minZ = 0, maxZ = 0, ringWidth = 2000;
    int outFrom[9] = {0, 1, 1, 1, 1, 1, 1, 1, 1};
};

struct Ward {
    WardId id = kNone;
    District level = District::Foundation;
    int ring = 0;                      // 0 = the core
    Segment segment = Segment::None;   // None for the core and nothing else
    Band band = Band::Mid;
    bool outskirts = false;            // past the last dense ring of its segment: no type, no band
    std::string type;                  // from the level's ward type list; empty for outskirts
    std::string code;                  // FND-Q2-NE-MARKET-LOW
    int buildings = 0;
    bool populated = false;            // residents and stories live here; otherwise crowd only
    float crowdScale = 1.0f;           // crowd density against the level's typical ward
    std::vector<WardId> neighbours;
    // Promotion budget (per ward, per shift).
    int promotionShift = -1;
    int promotionsThisShift = 0;
};

// ---------------------------------------------------------------------------------------------
// Events, rumours, bounties
// ---------------------------------------------------------------------------------------------

enum class EventKind : uint8_t {
    Genesis, PurifierFailed, PurifierRepaired, Shortage, ShortageEnded, Hoarding, Unrest, DebtDefault,
    Theft, Assault, Murder, Sabotage, Migration, FactionFormed, FactionJoined, FactionFractured,
    FactionCollapsed, Leaderless, SuccessionDispute, LeaderChosen, TerritoryDispute, Disappearance,
    SwornVengeance, BountyPosted, BountyTakenByRival, BountyExpired, BountyCompleted, MarkEscaped,
    MarkReleased, MarkFled, CrowdIncident, Promoted, Faded, Count
};

/** Narrative scale (Morpheus design, "Multiple layers of narrative"). */
enum class Scale : uint8_t { Personal, Local, District, City, World };

struct WorldEvent {
    EventId id = kNone;
    int shift = 0;
    EventKind kind = EventKind::Genesis;
    Scale scale = Scale::Local;
    District district = District::Foundation;
    PersonaId a = kNone;
    PersonaId b = kNone;
    FactionId faction = kNone;
    FactionId faction2 = kNone;
    int good = -1;
    double magnitude = 0.0;
    /** The event that led to this one. Following causes back gives a storyline. */
    EventId cause = kNone;
    /** Root of the cause chain: every event in one storyline shares it. */
    EventId thread = kNone;
    std::string text;
};

enum class RumourKind : uint8_t { RenKilled, RenBroughtIn, RenReleased, Sighting, Hoarding };

struct Rumour {
    RumourId id = kNone;
    RumourKind kind = RumourKind::Sighting;
    PersonaId subject = kNone;  // who it is about (kRen for Ren)
    PersonaId about = kNone;    // second party (the mark Ren took, the hoarder's level...)
    District where = District::Foundation;
    WardId ward = kNone;  // sightings: the ward the subject was in
    int shift = 0;
    EventId origin = kNone;
};

enum class BountyType : uint8_t { Street, HiddenWarrant, SkipTrace, Organisation, Succession, Saboteur };
enum class BountyState : uint8_t { Posted, Accepted, Completed, Failed, Expired, TakenByRival, Withdrawn };
enum class Outcome : uint8_t { CapturedAlive, Killed, ReleasedForBribe, Escaped };

/** A structured contract, fully validated before any text (or LLM) touches it. */
struct Bounty {
    BountyId id = kNone;
    BountyType type = BountyType::Street;
    BountyState state = BountyState::Posted;
    EventId origin = kNone;
    EventId thread = kNone;
    PersonaId mark = kNone;
    FactionId requesterFaction = kNone;  // the Ledger for street work
    PersonaId requesterPersona = kNone;  // a claimant, a victim's family...
    District district = District::Foundation;
    std::vector<Fragment> fragments;
    int decoys = 0;
    double payAlive = 0.0;
    double payDead = 0.0;
    bool aliveOnly = false;
    double bribe = 0.0;  // what the mark offers when cornered (0 = will not bargain)
    int postedShift = 0;
    int expiresShift = 0;
    int lastMovedShift = -1000;
    std::string offence;
    std::string worldEffect;
};

/** What the narrative director is allowed to steer: emphasis, never outcomes. */
struct DirectorConfig {
    std::string profile = "kith";
    double conflict = 0.45;
    double economy = 0.6;
    double social = 0.5;
    double exploration = 0.35;
    double intensity = 0.5;  // 0 calm .. 1 relentless
};

/** A validated contract the director has not surfaced yet. Unsurfaced work stays in the world:
 *  rivals can still take the mark, and the mark can still move, without the player ever seeing it. */
struct Candidate {
    Bounty bounty;
    double severity = 0.5;
    bool violent = false;
    int expiresShift = 0;
};

struct DirectorState {
    double tension = 0.0;
    std::map<EventId, int> threadOffers;  // storylines already surfaced, and how often
    std::vector<Candidate> pending;
    std::map<int, int> rejected;  // Invalid reason -> count, for balancing
};

// ---------------------------------------------------------------------------------------------
// The world
// ---------------------------------------------------------------------------------------------

struct World {
    uint64_t seed = 0;
    int shift = 0;
    Rng rng;
    Tuning tuning;
    DirectorConfig director;
    DirectorState directorState;

    std::array<DistrictState, kDistricts> districts{};
    std::vector<Persona> personas;
    std::vector<Faction> factions;
    std::vector<WorldEvent> events;
    std::vector<Rumour> rumours;
    std::vector<Bounty> bounties;
    std::vector<Ward> wards;
    /** How each level's grid was drawn, so the game can ask which ward a point is in (WardAt). */
    std::vector<WardFrame> wardFrames;
    /** City-wide promotions left (refilled daily), and crowd members already promoted, by crowd key. */
    int promotionsPool = 0;
    std::map<uint64_t, PersonaId> promotedFrom;

    /** Live territorial disputes: key (factionA, factionB, level) -> the event that opened it. */
    std::map<std::array<int, 3>, EventId> disputes;
    std::array<int, kDistricts> migrantsToday{};
    size_t eventsScanned = 0;  // bounty generator cursor into events

    /** Canonical organisations by role (kNone until genesis). */
    FactionId ledger = kNone, quietHand = kNone, ashgate = kNone, union_ = kNone, meridian = kNone,
              enforcers = kNone;

    int Day() const { return shift / (tuning.shifts_per_day > 0 ? tuning.shifts_per_day : 1); }
    bool IsDayStart() const { return tuning.shifts_per_day <= 1 || shift % tuning.shifts_per_day == 0; }
    Persona* P(PersonaId id) { return (id >= 0 && id < int(personas.size())) ? &personas[id] : nullptr; }
    const Persona* P(PersonaId id) const {
        return (id >= 0 && id < int(personas.size())) ? &personas[id] : nullptr;
    }
    Faction* F(FactionId id) { return (id >= 0 && id < int(factions.size())) ? &factions[id] : nullptr; }
    const Faction* F(FactionId id) const {
        return (id >= 0 && id < int(factions.size())) ? &factions[id] : nullptr;
    }
    DistrictState& D(District d) { return districts[int(d)]; }
    const Ward* W(WardId id) const { return (id >= 0 && id < int(wards.size())) ? &wards[id] : nullptr; }
    Ward* W(WardId id) { return (id >= 0 && id < int(wards.size())) ? &wards[id] : nullptr; }
    const DistrictState& D(District d) const { return districts[int(d)]; }
};

// Names for reports and templates.
const char* ToString(District d);
const char* ToString(Good g);
const char* ToString(Occupation o);
const char* ToString(EventKind k);
const char* ToString(Scale s);
const char* ToString(BountyType t);
const char* ToString(BountyState s);
const char* ToString(Outcome o);
const char* ToString(LifeState s);
const char* ToString(Segment s);
const char* ToString(Band b);
const char* ToString(Interaction i);
std::string Describe(const Fragment& f);

} // namespace morpheus
