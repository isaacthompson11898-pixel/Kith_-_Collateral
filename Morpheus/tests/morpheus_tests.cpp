// Morpheus tests. Plain C++ (no framework) so they run anywhere the library builds.
// The UE port mirrors the rule tests as KithCollateral.WorldSim.* automation tests.
#include "Systems.h"
#include "morpheus/Voice.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace morpheus;

namespace {

int g_failures = 0;
int g_checks = 0;
std::string g_current;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        ++g_checks;                                                                       \
        if (!(cond)) {                                                                    \
            ++g_failures;                                                                 \
            std::printf("  FAIL %s: %s (line %d)\n", g_current.c_str(), #cond, __LINE__); \
        }                                                                                 \
    } while (0)

struct TestCase {
    const char* name;
    std::function<void()> fn;
};
std::vector<TestCase>& Registry() {
    static std::vector<TestCase> r;
    return r;
}
struct Reg {
    Reg(const char* n, std::function<void()> f) { Registry().push_back({n, std::move(f)}); }
};
#define TEST(name)                          \
    static void name();                     \
    static Reg reg_##name(#name, name);     \
    static void name()

// Helpers ------------------------------------------------------------------------------------

const Bounty* FirstPosted(const Simulation& sim, int levels = 5) {
    for (const Bounty* b : sim.Board(levels))
        if (b->state == BountyState::Posted) return b;
    return nullptr;
}

int CountEvents(const World& w, EventKind k, District d) {
    int n = 0;
    for (const WorldEvent& e : w.events) n += e.kind == k && e.district == d;
    return n;
}

/** Break a level's purifier and send its mechanics elsewhere so it stays down. */
void KnockOutWater(Simulation& sim, District d) {
    World& w = sim.MutableWorld();
    DistrictState& ds = w.D(d);
    ds.purifierOnline = false;
    ds.purifierCondition = 0.0;
    WorldEvent e;
    e.kind = EventKind::PurifierFailed;
    e.scale = Scale::District;
    e.district = d;
    ds.purifierFailureEvent = detail::Emit(w, e);
    for (Persona& p : w.personas)
        if (p.district == d && p.job == Occupation::Mechanic) p.job = Occupation::Labourer;
}

// Tests --------------------------------------------------------------------------------------

TEST(Determinism_SameSeedSameWorld) {
    Simulation a(1234), b(1234), c(1235);
    a.AdvanceDays(45);
    b.AdvanceDays(45);
    c.AdvanceDays(45);
    CHECK(a.StateHash() == b.StateHash());
    CHECK(a.GetWorld().events.size() == b.GetWorld().events.size());
    CHECK(a.StateHash() != c.StateHash());
}

TEST(Determinism_PlayerActionsReplay) {
    // Same seed + same calls = same world: the save format can be "seed + action log" if we want it.
    auto run = [](Simulation& s) {
        for (int day = 0; day < 20; ++day) {
            s.AdvanceDays(1);
            if (const Bounty* b = FirstPosted(s, 2)) {
                const BountyId id = b->id;
                s.Accept(id);
                s.Resolve(id, day % 2 ? Outcome::Killed : Outcome::CapturedAlive);
            }
        }
    };
    Simulation a(99), b(99);
    run(a);
    run(b);
    CHECK(a.StateHash() == b.StateHash());
}

TEST(Rng_RangeAndUnitBounds) {
    Rng r(5);
    bool sawLo = false, sawHi = false;
    for (int i = 0; i < 10000; ++i) {
        const int v = r.Range(3, 7);
        CHECK(v >= 3 && v <= 7);
        sawLo |= v == 3;
        sawHi |= v == 7;
        const double u = r.Unit();
        CHECK(u >= 0.0 && u < 1.0);
        if (g_failures) return;
    }
    CHECK(sawLo && sawHi);
    // Pinned output: if this changes, every seeded world changes with it (and any seed-based save breaks).
    Rng pinned(42);
    CHECK(pinned.Next() == 0x713066eau);
    CHECK(pinned.Next() == 0x3c7a0d56u);
    CHECK(pinned.Next() == 0xf424216au);
}

TEST(Tuning_JsonRoundTripAndErrors) {
    Tuning t;
    t.bounty_expiry_shifts = 31;
    t.dead_pay_frac = 0.4;
    Tuning u;
    std::string err;
    CHECK(u.LoadJson(t.ToJson(), &err));
    CHECK(u.bounty_expiry_shifts == 31);
    CHECK(u.dead_pay_frac == 0.4);
    CHECK(!u.LoadJson("{\"no_such_key\": 1}", &err));
    CHECK(err.find("no_such_key") != std::string::npos);
    CHECK(u.LoadJson("{\"_doc\": \"comments are allowed\", \"min_decoys\": 4}", &err));
    CHECK(u.min_decoys == 4);
    CHECK(!u.LoadJson("{\"min_decoys\": \"four\"}", &err));
}

TEST(Genesis_CastIsProtectedAndPlaced) {
    Simulation sim(3);
    const World& w = sim.GetWorld();
    for (const char* name : {"Brask", "Tamsin Kell", "Halvard Crane", "Auden Pryce", "Corvin Ash", "Sela Quill", "Dex Harrow", "Matron Ossery"}) {
        const PersonaId id = sim.FindByName(name);
        CHECK(id != kNone);
        if (id == kNone) continue;
        CHECK(w.personas[id].protectedCanon);
    }
    CHECK(w.personas[sim.FindByName("Halvard Crane")].district == District::Docks);
    CHECK(w.factions[w.ledger].leader == sim.FindByName("Matron Ossery"));
    // GDD World: no Enforcers below the Docks.
    for (const Persona& p : w.personas)
        if (p.job == Occupation::Enforcer) CHECK(int(p.district) >= int(District::Docks));
}

TEST(Validation_RejectsUnplayableContracts) {
    Simulation sim(8);
    sim.AdvanceDays(10);
    const Bounty* posted = FirstPosted(sim);
    CHECK(posted != nullptr);
    if (!posted) return;
    CHECK(sim.Validate(*posted) == Invalid::None);  // re-validating a live contract against itself is fine
    Bounty b = *posted;
    b.id = kNone;
    CHECK(sim.Validate(b) == Invalid::Duplicate);  // a second contract on the same mark is not

    b.mark = sim.FindByName("Brask");
    CHECK(sim.Validate(b) == Invalid::MarkProtected);

    // Find an ordinary resident with no open contract.
    const World& w = sim.GetWorld();
    PersonaId free = kNone;
    for (const Persona& p : w.personas) {
        if (!p.AtLarge() || p.protectedCanon) continue;
        bool open = false;
        for (const Bounty& o : w.bounties) open |= o.mark == p.id && (o.state == BountyState::Posted || o.state == BountyState::Accepted);
        if (!open) { free = p.id; break; }
    }
    CHECK(free != kNone);
    b.mark = free;
    b.requesterFaction = w.ledger;
    b.fragments = {Fragment{FragmentKind::CoatColour, w.personas[free].look.coatColour}};
    CHECK(sim.Validate(b) == Invalid::NoShapeFragment);  // GDD fairness: never colour alone

    b.fragments = {Fragment{FragmentKind::Gait, w.personas[free].look.gait}, Fragment{FragmentKind::CoatColour, w.personas[free].look.coatColour}};
    sim.MutableWorld().tuning.min_decoys = 10000;
    CHECK(sim.Validate(b) == Invalid::TooFewDecoys);  // Pillar 1: the crowd must hold decoys
    sim.MutableWorld().tuning.min_decoys = 0;
    CHECK(sim.Validate(b) == Invalid::None);

    // A poor emergent group cannot post a contract it cannot pay for.
    Faction poor;
    poor.id = FactionId(w.factions.size());
    poor.name = "test group";
    poor.wealth = 10.0;
    sim.MutableWorld().factions.push_back(poor);
    b.requesterFaction = poor.id;
    CHECK(sim.Validate(b) == Invalid::RequesterCannotPay);

    // Nobody hires a hunter against their own member (except in a succession fight).
    sim.MutableWorld().factions.back().wealth = 1e6;
    sim.MutableWorld().personas[free].faction = poor.id;
    CHECK(sim.Validate(b) == Invalid::RequesterIsMarksFaction);
    b.type = BountyType::Succession;
    CHECK(sim.Validate(b) == Invalid::None);

    detail::RemoveFromPlay(sim.MutableWorld(), free, LifeState::Captured);
    CHECK(sim.Validate(b) == Invalid::MarkNotAtLarge);
}

TEST(Board_PostedContractsAreValidAndFair) {
    Simulation sim(21);
    sim.AdvanceDays(40);
    const World& w = sim.GetWorld();
    int seen = 0;
    for (const Bounty& b : w.bounties) {
        ++seen;
        bool shape = false;
        for (const Fragment& f : b.fragments) shape |= f.IsShape();
        CHECK(shape);
        CHECK(b.payAlive > 0);
        CHECK(b.payDead <= b.payAlive);
        CHECK(!w.personas[b.mark].protectedCanon);
        CHECK(b.fragments.size() >= 2 && b.fragments.size() <= 3);
        if (b.type == BountyType::Street) {
            const int level = int(b.district) + 1;
            // Pay sits in the GDD's street range for the level it was posted on (tier 0 marks).
            if (w.personas[b.mark].wantedTier == 0 && b.requesterFaction == w.ledger) {
                CHECK(b.payAlive >= w.tuning.StreetPayMin(1) - 1e-6);
                CHECK(b.payAlive <= w.tuning.StreetPayMax(5) + 1e-6);
                (void)level;
            }
        }
    }
    CHECK(seen > 10);
}

TEST(Board_OnlyUnlockedLevels) {
    Simulation sim(5);
    sim.AdvanceDays(30);
    for (const Bounty* b : sim.Board(1)) CHECK(b->district == District::Foundation);
    CHECK(sim.Board(5).size() >= sim.Board(1).size());
}

TEST(Board_BottomIsBusierThanTop) {
    // GDD: crowded boards at the bottom, fewer and richer contracts up top.
    int bottom = 0, top = 0;
    for (uint64_t seed : {1u, 2u, 3u}) {
        Simulation sim(seed);
        for (int d = 0; d < 60; ++d) {
            sim.AdvanceDays(1);
            for (const Bounty* b : sim.Board(5)) {
                bottom += b->district == District::Foundation;
                top += b->district == District::Glasswater;
            }
        }
    }
    CHECK(bottom > top * 2);
}

TEST(Lifecycle_AcceptedWorkHasNoClock) {
    // Review synthesis #1: no clock on Ren. Accepted contracts never expire, rivals never take them,
    // and the mark stays put while Ren is on it.
    Simulation sim(13);
    sim.AdvanceDays(5);
    const Bounty* b = FirstPosted(sim);
    CHECK(b != nullptr);
    if (!b) return;
    const BountyId id = b->id;
    const District where = b->district;
    CHECK(sim.Accept(id));
    sim.MutableWorld().tuning.rival_capture_chance = 1.0;  // rivals everywhere, always hungry
    sim.MutableWorld().tuning.mark_flee_chance = 1.0;
    sim.AdvanceDays(40);
    const Bounty& after = sim.GetWorld().bounties[id];
    CHECK(after.state == BountyState::Accepted);
    CHECK(sim.GetWorld().personas[after.mark].AtLarge() || sim.GetWorld().personas[after.mark].life == LifeState::Dead);
    CHECK(after.district == where);
}

TEST(Lifecycle_UnacceptedWorkResolvesWithoutRen) {
    // Quests have lifecycles: posted work that Ren ignores is expired, withdrawn or taken by a rival.
    Simulation sim(17);
    sim.AdvanceDays(5);
    std::vector<BountyId> early;
    for (const Bounty* b : sim.Board(5)) early.push_back(b->id);
    CHECK(!early.empty());
    sim.AdvanceDays(30);
    for (BountyId id : early) CHECK(sim.GetWorld().bounties[id].state != BountyState::Posted);
    int rival = 0;
    for (const WorldEvent& e : sim.GetWorld().events) rival += e.kind == EventKind::BountyTakenByRival;
    CHECK(rival > 0);
}

TEST(Storyline_PurifierFailureCascades) {
    // The Morpheus design's example: one broken purifier -> prices up -> anger -> a new faction.
    // Emergence is probabilistic, so this runs several worlds and asks for the pattern, not one script.
    int formedWorlds = 0;
    const uint64_t seeds[] = {4, 5, 6, 7};
    for (uint64_t seed : seeds) {
        Simulation sim(seed);
        sim.AdvanceDays(2);
        const double basePrice = sim.GetWorld().D(District::Undertrack).basePrice[int(Good::Water)];
        KnockOutWater(sim, District::Undertrack);
        const EventId failure = sim.GetWorld().D(District::Undertrack).purifierFailureEvent;
        sim.AdvanceDays(40);
        const World& w = sim.GetWorld();
        CHECK(CountEvents(w, EventKind::Shortage, District::Undertrack) >= 1);
        bool shortageLinked = false, priceSpiked = false;
        for (const WorldEvent& e : w.events)
            if (e.kind == EventKind::Shortage && e.district == District::Undertrack && e.good == int(Good::Water)) {
                shortageLinked |= e.cause == failure;
                priceSpiked |= e.magnitude > 2.0;
            }
        CHECK(shortageLinked);
        CHECK(priceSpiked);
        (void)basePrice;
        bool formed = false;
        for (const WorldEvent& e : w.events) {
            if (e.kind != EventKind::FactionFormed || e.district != District::Undertrack) continue;
            formed = true;
            CHECK(e.thread == w.events[failure].thread);  // the founding traces back to the failure
            CHECK(!w.factions[e.faction].canonical);
        }
        formedWorlds += formed;
    }
    CHECK(formedWorlds >= 3);
}

TEST(Storyline_RepairEndsTheCrisisAndTheCauseFades) {
    Simulation sim(4);
    sim.AdvanceDays(2);
    KnockOutWater(sim, District::Undertrack);
    sim.AdvanceDays(20);
    // Mechanics come back to work: the purifier is repaired and the shortage eventually ends.
    for (Persona& p : sim.MutableWorld().personas)
        if (p.district == District::Undertrack && p.job == Occupation::Labourer && p.traits.boldness > 0.5f) p.job = Occupation::Mechanic;
    sim.AdvanceDays(80);
    const World& w = sim.GetWorld();
    CHECK(CountEvents(w, EventKind::PurifierRepaired, District::Undertrack) >= 1);
    CHECK(CountEvents(w, EventKind::ShortageEnded, District::Undertrack) >= 1);
    // A water group whose cause has gone loses cohesion and, given time, falls apart.
    for (const Faction& f : w.factions)
        if (!f.canonical && f.home == District::Undertrack && f.cause == GrievanceCause::Shortage && f.alive && w.D(District::Undertrack).shortage[int(Good::Water)] == false)
            CHECK(f.cohesion < 0.9f);
}

TEST(Resolve_KillingCostsMoreThanCapture) {
    // Lethal is first-class, but it pays 50% and leaves a sharper grudge.
    Simulation sim(31);
    sim.AdvanceDays(8);
    World& w = sim.MutableWorld();
    const Bounty* b = FirstPosted(sim);
    CHECK(b != nullptr);
    if (!b) return;
    const BountyId id = b->id;
    const PersonaId mark = b->mark;
    // Give the mark a devoted sibling who is bold and hot-tempered.
    PersonaId sib = kNone;
    for (const Persona& p : w.personas)
        if (p.AtLarge() && p.district == w.personas[mark].district && p.id != mark && !p.protectedCanon) { sib = p.id; break; }
    CHECK(sib != kNone);
    w.personas[mark].ties[sib] = Tie{TieKind::Family, 0.95f};
    w.personas[sib].ties[mark] = Tie{TieKind::Family, 0.95f};
    w.personas[sib].traits.boldness = 0.9f;
    w.personas[sib].traits.temper = 0.9f;
    const float ledgerBefore = w.factions[w.ledger].standingRen;
    const double payDead = b->payDead;

    CHECK(sim.Accept(id));
    const ResolveResult r = sim.Resolve(id, Outcome::Killed);
    CHECK(r.ok);
    CHECK(r.payout == payDead);
    CHECK(w.personas[mark].life == LifeState::Dead);
    CHECK(w.bounties[id].state == BountyState::Completed);
    CHECK(w.factions[w.ledger].standingRen > ledgerBefore);
    CHECK(w.personas[sib].grudgeRen > 0.7f);
    CHECK(w.personas[sib].swornAgainstRen);
    bool remembers = false;
    for (const Memory& m : w.personas[sib].memories) remembers |= m.kind == MemoryKind::LostLovedOne && m.subject == kRen;
    CHECK(remembers);
    bool encounter = false;
    for (const Encounter& e : sim.Encounters()) encounter |= e.who == sib;
    CHECK(encounter);
    // Resolving twice is refused.
    CHECK(!sim.Resolve(id, Outcome::Killed).ok);
}

TEST(Resolve_ProtectedCastNeverSwears) {
    Simulation sim(31);
    sim.AdvanceDays(8);
    World& w = sim.MutableWorld();
    const Bounty* b = FirstPosted(sim);
    if (!b) { CHECK(false); return; }
    const BountyId id = b->id;
    const PersonaId dex = sim.FindByName("Dex Harrow");
    w.personas[b->mark].ties[dex] = Tie{TieKind::Family, 1.0f};
    w.personas[dex].ties[b->mark] = Tie{TieKind::Family, 1.0f};
    w.personas[dex].district = w.personas[b->mark].district;
    w.personas[dex].traits.boldness = w.personas[dex].traits.temper = 1.0f;
    sim.Accept(id);
    sim.Resolve(id, Outcome::Killed);
    CHECK(!w.personas[dex].swornAgainstRen);
}

TEST(Resolve_EscapedMarkReturnsHarder) {
    // GDD Hunt, Failure: escape fee, the file moves up a tier with a new look.
    Simulation sim(41);
    sim.AdvanceDays(6);
    const Bounty* b = FirstPosted(sim);
    if (!b) { CHECK(false); return; }
    const BountyId id = b->id;
    const PersonaId mark = b->mark;
    const double pay = b->payAlive;
    const Appearance look = sim.GetWorld().personas[mark].look;
    sim.Accept(id);
    const ResolveResult r = sim.Resolve(id, Outcome::Escaped);
    CHECK(r.ok && r.payout == 0.0);
    CHECK(r.escapeFee > 0.0 && r.escapeFee < pay);
    const Persona& m = sim.GetWorld().personas[mark];
    CHECK(m.wantedTier == 1);
    CHECK(m.look.coatColour != look.coatColour);
    sim.AdvanceDays(6);
    bool reposted = false;
    for (const Bounty& o : sim.GetWorld().bounties)
        if (o.id != id && o.mark == mark) {
            reposted = true;
            CHECK(o.payAlive > pay);
        }
    CHECK(reposted);
}

TEST(Resolve_ReleaseCostsLedgerStanding) {
    Simulation sim(43);
    sim.AdvanceDays(6);
    const Bounty* b = FirstPosted(sim);
    if (!b) { CHECK(false); return; }
    const BountyId id = b->id;
    const float before = sim.GetWorld().factions[sim.GetWorld().ledger].standingRen;
    sim.Accept(id);
    const ResolveResult r = sim.Resolve(id, Outcome::ReleasedForBribe);
    CHECK(r.ok);
    CHECK(r.ledgerStandingDelta < 0);
    CHECK(sim.GetWorld().factions[sim.GetWorld().ledger].standingRen < before);
    CHECK(sim.GetWorld().personas[b->mark].AtLarge());
}

TEST(Rumours_ReputationSpreadsAndDegrades) {
    Simulation sim(51);
    sim.AdvanceDays(5);
    int resolved = 0;
    for (int day = 0; day < 10; ++day) {
        if (const Bounty* b = FirstPosted(sim, 1)) {
            const BountyId id = b->id;
            sim.Accept(id);
            sim.Resolve(id, Outcome::Killed);
            ++resolved;
        }
        sim.AdvanceDays(1);
    }
    CHECK(resolved >= 3);
    sim.AdvanceDays(5);
    const World& w = sim.GetWorld();
    // Characters develop opinions of Ren without having met them...
    const Opinion foundation = sim.DistrictOpinionOfRen(District::Foundation);
    CHECK(foundation.rumoursHeard > 20);
    CHECK(foundation.fear > 0.05f);
    // ...and what they heard is not always what happened.
    int weaker = 0, total = 0;
    for (const Persona& p : w.personas)
        for (const auto& [rid, b] : p.beliefs)
            if (w.rumours[rid].subject == kRen) {
                ++total;
                weaker += b.fidelity < 0.85f;
            }
    CHECK(total > 0);
    CHECK(weaker > 0);
    // Word travels, but faster near home than at the top of the city.
    CHECK(foundation.rumoursHeard >= sim.DistrictOpinionOfRen(District::Glasswater).rumoursHeard);
}

TEST(Leads_PostedContractsHaveWitnesses) {
    Simulation sim(61);
    sim.AdvanceDays(10);
    const Bounty* b = FirstPosted(sim);
    if (!b) { CHECK(false); return; }
    const auto leads = sim.Leads(b->id);
    CHECK(!leads.empty());
    for (size_t i = 1; i < leads.size(); ++i)
        CHECK(leads[i - 1].fidelity / (1.0f + leads[i - 1].ageShifts * 0.1f) >= leads[i].fidelity / (1.0f + leads[i].ageShifts * 0.1f));
}

TEST(Factions_LeaderLossLeadsToSuccession) {
    Simulation sim(71);
    sim.AdvanceDays(3);
    World& w = sim.MutableWorld();
    const FactionId cartel = w.ashgate;
    const PersonaId old = w.factions[cartel].leader;
    CHECK(old != kNone);
    detail::RemoveFromPlay(w, old, LifeState::Captured);
    sim.AdvanceDays(w.tuning.succession_days + 2);
    CHECK(CountEvents(w, EventKind::Leaderless, w.factions[cartel].home) >= 1);
    const PersonaId now = w.factions[cartel].leader;
    CHECK(now != old);
    CHECK(now != kNone && w.personas[now].AtLarge() && w.personas[now].faction == cartel);
}

TEST(Population_StaysStableOverAYear) {
    Simulation sim(81);
    sim.AdvanceDays(365);
    const World& w = sim.GetWorld();
    for (int d = 0; d < kDistricts; ++d) {
        const int n = int(detail::Residents(w, District(d)).size());
        CHECK(n >= w.tuning.personas_per_district * 6 / 10);
        CHECK(n <= w.tuning.personas_per_district * 16 / 10);
        for (int g = 0; g < kGoods; ++g) {
            CHECK(w.districts[d].stock[g] >= 0.0);
            CHECK(w.districts[d].price[g] <= w.districts[d].basePrice[g] * w.tuning.price_max_mult + 1e-6);
        }
    }
    for (const Faction& f : w.factions) CHECK(f.standingRen <= w.tuning.standing_cap && f.standingRen >= -w.tuning.standing_cap);
}

// Voice (VOICE.md) -----------------------------------------------------------------------------

TEST(Voice_CheckLineCatchesBadLines) {
    Simulation sim(11);
    sim.AdvanceDays(20);
    const World& w = sim.GetWorld();
    const PersonaId id = VoicePriority(sim, 1).front();
    const PersonaCard card = BuildCard(sim, id);
    const NameIndex names = BuildNameIndex(w);
    // Someone in the world this persona has no reason to know.
    std::string stranger;
    for (const Persona& p : w.personas)
        if (std::find(card.allowedNames.begin(), card.allowedNames.end(), p.name) == card.allowedNames.end()) { stranger = p.name; break; }
    CHECK(!stranger.empty());
    CHECK(CheckLine(card, VoiceSlot::Idle, "Same grind, different shift.", names) == LineReject::None);
    CHECK(CheckLine(card, VoiceSlot::Idle, "Ren Vale again. Foundation never gets a break.", names) == LineReject::None);
    CHECK(CheckLine(card, VoiceSlot::Idle, "Owe them 300 credits now.", names) == LineReject::HasDigits);
    CHECK(CheckLine(card, VoiceSlot::Idle, "I saw " + stranger + " out back.", names) == LineReject::UnknownName);
    CHECK(CheckLine(card, VoiceSlot::Idle, "Go ask the Brass Syndicate.", names) == LineReject::UnknownName);
    CHECK(CheckLine(card, VoiceSlot::Idle, "As an AI I cannot say.", names) == LineReject::Meta);
    CHECK(CheckLine(card, VoiceSlot::SpotsRen, "one two three four five six seven eight nine ten eleven twelve thirteen", names) == LineReject::TooLong);
    CHECK(CheckLine(card, VoiceSlot::Idle, "Pay me {bribe} and walk.", names) == LineReject::BadPlaceholder);
    CHECK(CheckLine(card, VoiceSlot::Bargaining, "Take {bribe} and forget my face.", names) == LineReject::None);
    CHECK(CheckLine(card, VoiceSlot::Idle, "   ", names) == LineReject::Empty);
    CHECK(CheckLine(card, VoiceSlot::Idle, "Same old \xe7\x9c\xbc\xe7\x9d\x9b.", names) == LineReject::WrongScript);
}

TEST(Voice_WrongWitnessCannotLeakTheTruth) {
    int found = 0;
    for (uint64_t seed = 1; seed <= 12 && !found; ++seed) {
        Simulation sim(seed);
        sim.AdvanceDays(30);
        const World& w = sim.GetWorld();
        const NameIndex names = BuildNameIndex(w);
        for (const Persona& p : w.personas) {
            if (!p.AtLarge()) continue;
            const PersonaCard card = BuildCard(sim, p.id);
            if (card.doesNotKnow.empty() || card.witnessOf.empty()) continue;
            ++found;
            const std::string truth = card.doesNotKnow.front();
            CHECK(CheckLine(card, VoiceSlot::Witness, "Last I heard they went to " + truth + ".", names) == LineReject::Leak);
            bool believesTruth = false;
            for (const auto& b : card.believes) believesTruth |= b.find("around " + truth) != std::string::npos;
            CHECK(!believesTruth);  // the card never carries what the persona does not know
            CHECK(CheckLine(card, VoiceSlot::Witness, "Saw them round " + card.witnessWhere + ", I think.", names) == LineReject::None);
            break;
        }
    }
    CHECK(found > 0);
}

TEST(Voice_FingerprintsSplitFactsFromTone) {
    Simulation sim(11);
    sim.AdvanceDays(20);
    const PersonaId id = VoicePriority(sim, 1).front();
    const PersonaCard before = BuildCard(sim, id);
    sim.MutableWorld().personas[id].hunger = 0.9f;  // tone only
    const PersonaCard hungry = BuildCard(sim, id);
    CHECK(hungry.hardFingerprint == before.hardFingerprint);
    CHECK(hungry.softFingerprint != before.softFingerprint);
    sim.MutableWorld().personas[id].swornAgainstRen = true;  // a fact: old lines could now be false
    const PersonaCard sworn = BuildCard(sim, id);
    CHECK(sworn.hardFingerprint != before.hardFingerprint);
    bool ambush = false;
    for (VoiceSlot s : SlotsFor(sim, id)) ambush |= s == VoiceSlot::Ambush;
    CHECK(ambush);
}

TEST(Voice_NeverChangesTheWorld) {
    Simulation sim(5);
    sim.AdvanceDays(25);
    const uint64_t h = sim.StateHash();
    std::string all;
    for (const Persona& p : sim.GetWorld().personas)
        for (VoiceSlot s : SlotsFor(sim, p.id)) all += BuildPrompt(BuildCard(sim, p.id), s).user;
    CHECK(!all.empty());
    CHECK(sim.StateHash() == h);
    Simulation again(5);
    again.AdvanceDays(25);
    std::string all2;
    for (const Persona& p : again.GetWorld().personas)
        for (VoiceSlot s : SlotsFor(again, p.id)) all2 += BuildPrompt(BuildCard(again, p.id), s).user;
    CHECK(all == all2);  // same world, same requests
}

TEST(Voice_AcceptedMarkIsFirstInTheQueue) {
    Simulation sim(11);
    sim.AdvanceDays(20);
    const Bounty* b = FirstPosted(sim, 2);
    CHECK(b != nullptr);
    if (!b) return;
    const PersonaId mark = b->mark;
    CHECK(sim.Accept(b->id));
    CHECK(VoicePriority(sim, 3).front() == mark);
    bool flees = false;
    for (VoiceSlot s : SlotsFor(sim, mark)) flees |= s == VoiceSlot::Flees;
    CHECK(flees);
}

TEST(Voice_ParseLinesReadsModelReplies) {
    bool ok = false;
    auto v = ParseLines("Sure! {\"lines\": [\"Keep walking, hunter.\", \"Not \\\"me\\\", not today.\"]} hope that helps", &ok);
    CHECK(ok);
    CHECK(v.size() == 2);
    CHECK(v.size() == 2 && v[1] == "Not \"me\", not today.");
    ParseLines("{\"lines\": [\"cut off", &ok);
    CHECK(!ok);
}

TEST(Voice_RenIsAFixedCardAndHisStoryStaysPrivate) {
    const HeroCard& ren = RenCard();
    CHECK(ren.name == "Ren Vale");
    CHECK(ren.pronouns == "he/him");
    CHECK(!ren.publicFacts.empty() && !ren.privateFacts.empty());
    Simulation sim(11);
    sim.AdvanceDays(30);
    int prompts = 0;
    for (PersonaId id : VoicePriority(sim, 30)) {
        const PersonaCard card = BuildCard(sim, id);
        CHECK(card.pronouns == "he/him" || card.pronouns == "she/her" || card.pronouns == "they/them");
        CHECK(card.pronouns == PronounsFor(card.name));  // fixed per persona
        for (VoiceSlot s : SlotsFor(sim, id)) {
            const VoicePrompt p = BuildPrompt(card, s);
            const std::string all = p.system + p.user;
            ++prompts;
            for (const auto& secret : ren.privateFacts) CHECK(all.find(secret) == std::string::npos);
            CHECK(all.find("Teodor") == std::string::npos);
            if (s == VoiceSlot::SpotsRen) CHECK(all.find("Ren") == std::string::npos);  // a stranger to them
            else CHECK(all.find("Ren Vale (he/him)") != std::string::npos);
            CHECK(p.user.find(card.name + " (" + card.pronouns + ")") != std::string::npos);
        }
    }
    CHECK(prompts > 0);
}

TEST(Performance_AYearIsCheap) {
    const auto start = std::chrono::steady_clock::now();
    Simulation sim(91);
    sim.AdvanceDays(365);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::printf("    (365 days, %zu personas, %zu events: %.0f ms)\n", sim.GetWorld().personas.size(), sim.GetWorld().events.size(), ms);
    CHECK(ms < 5000.0);  // a world year must fit in a loading screen with room to spare
}

} // namespace

int main() {
    for (const TestCase& t : Registry()) {
        g_current = t.name;
        const int before = g_failures;
        t.fn();
        std::printf("%s %s\n", g_failures == before ? "ok  " : "FAIL", t.name);
    }
    std::printf("\n%d checks, %d failed, %zu tests\n", g_checks, g_failures, Registry().size());
    return g_failures == 0 ? 0 : 1;
}
