#pragma once
// Morpheus — the emergent world engine for Kith & Collateral.
// Public surface. The UE layer (UKCWorldSimSubsystem, planned) owns one Simulation and calls only this.
#include "morpheus/World.h"

#include <string>
#include <vector>

namespace morpheus {

/** Why a candidate contract was refused. The board only ever shows contracts that passed. */
enum class Invalid : uint8_t {
    None, MarkMissing, MarkNotAtLarge, MarkProtected, Duplicate, NoShapeFragment, TooFewDecoys,
    RequesterCannotPay, RequesterIsMarksFaction, ZeroPay
};
const char* ToString(Invalid v);

/** How Ren closed a contract, as the game reports it. */
struct ResolveContext {
    bool witnessed = true;  // done in public: rumours start from bystanders
    bool loud = false;      // went loud on an organisation (GDD Case it or crash it)
};

struct ResolveResult {
    bool ok = false;
    std::string error;
    double payout = 0.0;
    double escapeFee = 0.0;  // the game charges it (GDD Money out: escape fees)
    double ledgerStandingDelta = 0.0;
    double factionStandingDelta = 0.0;
    std::vector<EventId> events;  // consequences, in order
};

/** A lead for the Locate phase: what someone in the crowd believes about where a mark went.
 *  Can be stale, weak or plain wrong; the game shows fidelity as how sure the witness sounds. */
struct Lead {
    PersonaId witness = kNone;
    District where = District::Foundation;
    int ageShifts = 0;
    float fidelity = 0.0f;
    bool wrong = false;  // for debug views and tests only; never shown to the player
};

/** How a persona feels about Ren, built only from what they have heard (rumours) and lived (memories). */
struct Opinion {
    float fear = 0.0f;
    float respect = 0.0f;
    float grudge = 0.0f;
    int rumoursHeard = 0;
};

/** A personal-scale situation that is not a contract: someone coming for Ren. */
struct Encounter {
    PersonaId who = kNone;
    District where = District::Foundation;
    EventId origin = kNone;
    std::string why;
};

class Simulation {
public:
    explicit Simulation(uint64_t seed, const Tuning& tuning = Tuning(), const DirectorConfig& director = DirectorConfig());

    /** One shift of world time. The game calls this when Ren finishes a contract, rides a lift or rests. */
    void AdvanceShift();
    void AdvanceDays(int days);

    const World& GetWorld() const { return world_; }
    World& MutableWorld() { return world_; }  // tests and debug tools only

    // --- Board -------------------------------------------------------------------------------
    /** Posted contracts on unlocked levels (1 = Foundation only). The rest of the world keeps running. */
    std::vector<const Bounty*> Board(int unlockedLevels) const;
    bool Accept(BountyId id, std::string* error = nullptr);
    ResolveResult Resolve(BountyId id, Outcome outcome, const ResolveContext& context = ResolveContext());
    std::vector<Lead> Leads(BountyId id) const;
    /** Ren brings a load of a good to a level (a story branch's Fetch activity). Returns the amount added. */
    double DeliverGoods(District d, Good g);
    /** What a fetch load of a good costs Ren where it is cheapest. */
    double FetchCost(Good g) const;
    /** Candidate check used by the generator; public so tests and the UE debug view can call it. */
    Invalid Validate(const Bounty& candidate) const;

    // --- Reputation and threats --------------------------------------------------------------
    Opinion OpinionOfRen(PersonaId id) const;
    Opinion DistrictOpinionOfRen(District d) const;
    std::vector<Encounter> Encounters() const;

    // --- Story hooks -------------------------------------------------------------------------
    /** Named cast seeded at genesis (Brask, Tamsin Kell, Corvin Ash...). kNone if absent. */
    PersonaId FindByName(const std::string& name) const;

    // --- Debug -------------------------------------------------------------------------------
    /** Hash of the whole state: same seed + same calls = same hash, on every compiler. */
    uint64_t StateHash() const;
    /** Events of one storyline, oldest first. */
    std::vector<const WorldEvent*> Thread(EventId thread) const;

private:
    World world_;
};

} // namespace morpheus
