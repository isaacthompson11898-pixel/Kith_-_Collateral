#pragma once
// Internal: the engines and the helpers they share. Not part of the public surface.
#include "morpheus/Simulation.h"
#include "morpheus/Wards.h"

#include <vector>

namespace morpheus {
namespace detail {

// Engines, in tick order (Simulation::AdvanceShift).
void Genesis(World& w);
void TickEconomy(World& w);      // day start: production, consumption, wages, prices, purifiers, trade
void TickNeeds(World& w);        // day start: eating, debt payments, grievance
void TickPersonas(World& w);     // every shift: each persona picks one action
void TickFactions(World& w);     // day start: dues, territory, cohesion, formation, fracture, succession
void TickBounties(World& w);     // every shift: generate, validate, direct, run the board's lifecycle

Invalid ValidateBounty(const World& w, const Bounty& b);
PersonaId SpawnPersona(World& w, District d);  // a newborn or newcomer, no ties yet
void FactionClash(World& w, PersonaId attacker, PersonaId target, EventId cause);

// Wards (Wards.cpp).
void SetUpWards(World& w, std::vector<Ward> wards);  // install a grid and place every resident
void SettleWards(World& w);                           // every shift: anyone whose level changed gets a ward there
void SettleWard(World& w, Persona& p);
void TickWards(World& w);                             // day start: refill the promotion pool, fade the forgotten
int JobFit(const World& w, const Ward& wd, const Persona& p);
int LevelJobWeight(District d, Occupation job);
FactionId LeanFaction(const World& w, const Ward& wd);
WardId BelievedWard(const World& w, const Rumour& r, RumourId id, PersonaId believer, District where, bool distorted);
CrowdMember MakeCrowdMember(const World& w, WardId ward, uint32_t slot);

// Shared helpers.
EventId Emit(World& w, WorldEvent e);
void Remember(World& w, Persona& p, MemoryKind kind, int32_t subject, float valence);
RumourId StartRumour(World& w, Rumour r, const std::vector<PersonaId>& hearers, float fidelity);
void Hear(World& w, Persona& listener, RumourId id, const Belief& belief);
std::vector<PersonaId> Residents(const World& w, District d, PersonaId exclude = kNone);
std::vector<PersonaId> PickResidents(World& w, District d, int count, PersonaId exclude = kNone);
int MemberCount(const World& w, FactionId f);
std::vector<PersonaId> Members(const World& w, FactionId f);
float& Relation(World& w, FactionId a, FactionId b);
/** Take a persona out of play (captured, dead, fled). Leaders leave their faction leaderless. */
void RemoveFromPlay(World& w, PersonaId id, LifeState state);
/** Close ties of the persona take a grudge against whoever took them (kRen or a rival hunter). */
std::vector<EventId> SpreadGrudge(World& w, PersonaId victim, int32_t culprit, float weight, EventId cause);
District Adjacent(World& w, District d);
/** Ren hands a load of a good to a level (a story branch's Fetch). Returns the amount added to stock. */
double DeliverGoods(World& w, District d, Good g);
double FetchCost(const World& w, Good g);
/** Where a persona thinks a sighting put its subject: a distorted belief points at another level. */
District BelievedWhere(const Rumour& r, RumourId id, PersonaId believer, bool distorted);
const std::string& NameOf(const World& w, PersonaId id);
std::string FactionName(const World& w, FactionId id);
std::string Narrate(const World& w, const WorldEvent& e);
std::string RandomName(Rng& rng);
std::vector<Fragment> PickFragments(World& w, const Persona& mark);
int CountDecoys(const World& w, const Persona& mark, const std::vector<Fragment>& fragments);

} // namespace detail
} // namespace morpheus
