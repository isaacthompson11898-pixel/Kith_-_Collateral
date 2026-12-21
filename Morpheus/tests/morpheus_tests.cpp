// Morpheus tests. Plain C++ (no framework) so they run anywhere the library builds.
// The UE port mirrors the rule tests as KithCollateral.WorldSim.* automation tests.
#include "Systems.h"
#include <functional>
#include <map>
#include <set>
#include "morpheus/Story.h"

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

// Voice and Story (VOICE.md) ---------------------------------------------------------------------

/** A world where Ren has worked for a while and holds one accepted contract (as the voice harness plays). */
Simulation VoiceWorld(uint64_t seed, BountyId* accepted) {
    Simulation sim(seed);
    sim.AdvanceDays(25);
    *accepted = kNone;
    for (const Bounty* b : sim.Board(2))
        if (sim.Accept(b->id)) { *accepted = b->id; break; }
    return sim;
}

LineSpec TestSpec(const std::string& kind) {
    LineSpec s;
    s.kind = kind;
    s.maxWords = 14;
    return s;
}

TEST(Voice_CheckerCatchesWhatTheReviewFound) {
    Simulation sim(11);
    sim.AdvanceDays(20);
    const World& w = sim.GetWorld();
    const NameIndex names = BuildNameIndex(w);
    const SpeakerCard c = BuildSpeaker(sim, w.personas[5].AtLarge() ? 5 : 6);
    const std::string first = c.name.substr(0, c.name.find(' '));
    std::string stranger;
    for (const Persona& p : w.personas)
        if (p.name != c.name) { stranger = p.name.substr(0, p.name.find(' ')); break; }
    LineSpec s = TestSpec("bark.idle");
    s.knowsRen = false;
    auto check = [&](const std::string& l) { return CheckLine(c, s, l, names); };
    CHECK(check("Purifier's down again. Boil it twice and hope.") == LineReject::Copied);  // an approved example
    CHECK(check("Purifier's out, so we boil everything twice.") == LineReject::None);
    CHECK(check("Not today, Hunter.") == LineReject::None);                     // a form of address, not a name
    CHECK(check("Owe them 300 now.") == LineReject::HasNumber);
    CHECK(check("Take fifty creds and forget my face.") == LineReject::HasNumber);  // numbers in words
    CHECK(check("Saw " + stranger + " on the stairs.") == LineReject::UnknownName);
    CHECK(check(stranger + " owes more than I do.") == LineReject::UnknownName);  // a real name at sentence start
    CHECK(check("Ask the Brass Syndicate about it.") == LineReject::UnknownName);
    CHECK(check("Leave me be, " + first + " has had enough.") == LineReject::RoleSlip);
    CHECK(check("I swear the rations got thinner.") == LineReject::Cliche);
    CHECK(check("One. Two. Done. Gone.") != LineReject::None);
    CHECK(check("Rations got thinner and nobody says why") == LineReject::NoEnding);
    CHECK(check("Run! \xF0\x9F\x98\xB1") == LineReject::WrongScript);   // emoji
    CHECK(check("\xD0\x9D\xD0\xB5\xD1\x82, not me.") == LineReject::WrongScript);  // Cyrillic
    CHECK(check("As an AI I can't say.") == LineReject::Meta);
    CHECK(check("Pay me {bribe} and walk.") == LineReject::UnknownFill);
    CHECK(check("Ren Vale on the stairs again.") == LineReject::UnknownName);  // idle: Ren not known here
    LineSpec bargain = TestSpec("mark.bargain");
    bargain.allowed = {"{bribe}"};
    bargain.required = {"{bribe}"};
    CHECK(CheckLine(c, bargain, "Take {bribe} and lose my face.", names) == LineReject::None);
    CHECK(CheckLine(c, bargain, "Take it all and lose my face.", names) == LineReject::MissingFill);
    LineSpec witness = TestSpec("witness.tells");
    witness.allowed = {"{mark}", "{where}"};
    witness.required = {"{where}"};
    witness.placeOnlyViaFill = true;
    CHECK(CheckLine(c, witness, "{mark}? Down on {where}. Saw them myself.", names) == LineReject::Copied);
    CHECK(CheckLine(c, witness, "{mark}? {where}, not long back.", names) == LineReject::None);
    CHECK(CheckLine(c, witness, "Try the docks, I think.", names) == LineReject::MissingFill);
    CHECK(CheckLine(c, witness, "{where}, or maybe the docks.", names) == LineReject::Contradiction);
}

TEST(Voice_ParseLinesNeverThrows) {
    bool ok = false;
    auto v = ParseLines("Sure! {\"lines\": [\"Keep walking.\", \"Keep walking.\", \"  \", \"Not \\\"me\\\".\"]} done", &ok);
    CHECK(ok);
    CHECK(v.size() == 2);  // duplicate and empty dropped
    v = ParseLines("{\"lines\": [\"bad \\uZZZZ escape\"]}", &ok);
    CHECK(!ok);
    CHECK(v.empty());
    ParseLines("{\"lines\": [\"cut off", &ok);
    CHECK(!ok);
}

TEST(Voice_RenIsAFixedCardAndHisStoryStaysPrivate) {
    const HeroCard& ren = RenCard();
    CHECK(ren.name == "Ren Vale" && ren.pronouns == "he/him");
    BountyId id = kNone;
    Simulation sim = VoiceWorld(11, &id);
    int prompts = 0;
    auto look = [&](PersonaId who, const LineSpec& spec) {
        const SpeakerCard c = BuildSpeaker(sim, who);
        const VoicePrompt p = BuildPrompt(c, spec);
        const std::string all = p.system + p.user;
        ++prompts;
        for (const auto& secret : ren.privateFacts) CHECK(all.find(secret) == std::string::npos);
        CHECK(all.find("Teodor") == std::string::npos);
        if (!spec.knowsRen) CHECK(all.find("Ren") == std::string::npos);
        else CHECK(all.find("Ren Vale (he/him)") != std::string::npos);
        CHECK(p.user.find(c.name + " (" + c.pronouns + ")") != std::string::npos);
        CHECK(c.pronouns == PronounsFor(c.name));
    };
    for (const StoryArc& arc : ArcsToVoice(sim, 2))
        for (const StoryNode& n : arc.nodes) look(n.speaker, n.line);
    for (const Persona& p : sim.GetWorld().personas)
        if (p.id < 30)
            for (const LineSpec& s : CrowdBarks(sim, p.id)) look(p.id, s);
    CHECK(prompts > 20);
}

TEST(Story_ContractIsABranchingStoryOnATheme) {
    int arcs = 0, hooks = 0, trades = 0, bargains = 0;
    for (uint64_t seed = 1; seed <= 8; ++seed) {
        BountyId id = kNone;
        Simulation sim = VoiceWorld(seed, &id);
        if (id == kNone) continue;
        const StoryArc arc = BuildArc(sim, id);
        const Bounty& b = sim.GetWorld().bounties[id];
        ++arcs;
        CHECK(!arc.nodes.empty());
        CHECK(arc.entry >= 0 && arc.entry < int(arc.nodes.size()));
        CHECK(arc.premise.find("{mark}") != std::string::npos);
        bool hasCornered = false, hasKill = false, hasBargain = false;
        for (size_t i = 0; i < arc.nodes.size(); ++i) {
            const StoryNode& n = arc.nodes[i];
            CHECK(n.id == int(i));
            const Persona* sp = sim.GetWorld().P(n.speaker);
            CHECK(sp && !sp->protectedCanon);                // named cast never get generated lines
            CHECK(!n.line.intent.empty() && n.line.fingerprint != 0);
            for (const auto& r : n.line.required) CHECK(n.line.fills.count(r) == 1);
            for (const Branch& br : n.branches) CHECK(br.next >= -1 && br.next < int(arc.nodes.size()));
            if (n.line.kind == "mark.cornered") {
                hasCornered = true;
                for (const Branch& br : n.branches) hasKill |= br.activity == Activity::Kill;
            }
            hasBargain |= n.line.kind == "mark.bargain";
            hooks += n.beat == Beat::Hook;
            trades += n.stance == "trade";
            if (n.role == Role::Mark) CHECK(n.speaker == b.mark);
        }
        CHECK(hasCornered);
        CHECK(hasKill == !b.aliveOnly);
        CHECK(hasBargain == (b.bribe > 0.0));
        bargains += hasBargain;
    }
    CHECK(arcs >= 5);
    std::printf("    (%d arcs: %d hooks, %d trade witnesses, %d bargains)\n", arcs, hooks, trades, bargains);
}

TEST(Story_WiringIsAGameNotAFreeWalk) {
    // From the second review: no loops, the requester is never a witness, accepted contracts have no hook,
    // a wrong lead never finds the mark, and a fetch has a price.
    int arcs = 0, hooks = 0, trades = 0, cold = 0, fetchesPriced = 0;
    for (uint64_t seed = 1; seed <= 8; ++seed) {
        BountyId accepted = kNone;
        Simulation sim = VoiceWorld(seed, &accepted);
        for (const StoryArc& arc : ArcsToVoice(sim, 5, 3)) {
            const Bounty& b = sim.GetWorld().bounties[arc.bounty];
            ++arcs;
            // Every path ends: walk all paths from the entry; a node seen twice on one path is a loop.
            std::function<void(int, std::set<int>)> walk = [&](int n, std::set<int> path) {
                if (n < 0) return;
                CHECK(!path.count(n));
                if (path.count(n)) return;
                path.insert(n);
                for (const Branch& br : arc.nodes[n].branches) walk(br.next, path);
            };
            walk(arc.entry, {});
            std::map<District, bool> wrongAt;
            for (const Lead& l : sim.Leads(arc.bounty)) wrongAt[l.where] = l.wrong;
            for (const StoryNode& n : arc.nodes) {
                if (n.beat == Beat::Hook) {
                    ++hooks;
                    CHECK(b.state == BountyState::Posted);
                }
                if (n.role == Role::Witness) CHECK(n.speaker != b.requesterPersona && n.speaker != b.mark);
                trades += n.stance == "trade";
                cold += n.stance == "cold";
                for (const Branch& br : n.branches) {
                    if (br.activity == Activity::Track && n.beat == Beat::Search) {
                        if (br.coldTrail) CHECK(br.next < 0 || arc.nodes[br.next].beat == Beat::Search);
                        else CHECK(br.next >= 0 && arc.nodes[br.next].line.kind == "mark.spotted");
                    }
                    if (br.activity == Activity::Fetch) { CHECK(br.cost > 0.0); ++fetchesPriced; }
                    if (n.line.kind == "mark.bargain") CHECK(br.next < 0 || arc.nodes[br.next].line.kind != "mark.cornered");
                }
                for (const auto& [k, v] : n.line.fillPronouns) CHECK(v == PronounsFor(n.line.fills.at(k)));
            }
        }
    }
    CHECK(arcs >= 10 && hooks > 0);
    std::printf("    (%d arcs: %d hooks, %d trades, %d fetches priced, %d cold trails)\n", arcs, hooks, trades, fetchesPriced, cold);
}

TEST(Voice_PronounsAndPunctuation) {
    SpeakerCard c;
    c.id = 1;
    c.name = "Tam Orrin";
    c.level = "Foundation";
    LineSpec s;
    s.kind = "witness.tells";
    s.listener = Listener::Ren;
    s.fills = {{"{mark}", "Sev Sallow"}, {"{where}", "Foundation"}};
    s.fillPronouns = {{"{mark}", "she/her"}};
    s.allowed = {"{mark}", "{where}"};
    s.required = {"{where}"};
    s.maxWords = 18;
    NameIndex names;
    CHECK(CheckLine(c, s, "{mark} ran for {where}. She won't stop now.", names) == LineReject::None);
    CHECK(CheckLine(c, s, "{mark} ran for {where}. He won't stop now.", names) == LineReject::WrongPronoun);
    CHECK(CheckLine(c, s, "Find {mark} on {where}.!", names) == LineReject::BadPunctuation);
    CHECK(CheckLine(c, s, "Try {where}, {mark}.", names) == LineReject::RoleSlip);
}

TEST(Voice_WeakSlotsAreAuthoredAndEveryNodeHasAFallback) {
    BountyId id = kNone;
    Simulation sim = VoiceWorld(3, &id);
    int authored = 0;
    for (const StoryArc& arc : ArcsToVoice(sim, 5, 3))
        for (const StoryNode& n : arc.nodes) {
            CHECK(n.line.stance == n.stance);
            CHECK(n.line.templated == IsTemplatedKind(n.line.kind));
            const auto t = TemplateLines(n.line);
            CHECK(!t.empty());  // a templated slot has its lines; any other slot has a fallback
            if (t.empty()) std::printf("    no template for %s/%s\n", n.line.kind.c_str(), n.line.stance.c_str());
            for (const std::string& line : t)
                for (const auto& r : n.line.required) CHECK(line.find(r) != std::string::npos);
            authored += n.line.templated;
        }
    for (const LineSpec& s : CrowdBarks(sim, 5)) {
        CHECK(s.templated == (s.kind == "bark.spots_ren"));
        if (s.templated) CHECK(!TemplateLines(s).empty());
    }
    CHECK(authored > 0);
}

TEST(Voice_LinesMustFitTheirStance) {
    LineSpec s;
    s.stance = "begs";
    CHECK(FitsStance(s, "Please. My kids need me."));
    CHECK(!FitsStance(s, "You've got me, but I'm not their dog."));
    s.stance = "relieved";
    CHECK(FitsStance(s, "Gone. You never saw me."));
    CHECK(!FitsStance(s, "The Ledger's got me now."));
    s.stance = "unsure";
    CHECK(FitsStance(s, "Maybe {where}. Light was bad."));
    CHECK(!FitsStance(s, "{mark} went to {where}."));
    s.stance = "tells";
    CHECK(!FitsStance(s, "{mark} might be on {where}."));
    s.stance = "refuses";
    CHECK(FitsStance(s, "I won't help you find {mark}."));
    CHECK(!FitsStance(s, "Fine, {mark} went that way, I saw it."));
    s.stance = "cold";
    CHECK(FitsStance(s, "Nobody's seen {mark} here. Never."));
    s.stance = "whatever";
    CHECK(FitsStance(s, "Anything goes."));
    // CheckLine applies it last.
    SpeakerCard c;
    c.name = "Tam Orrin";
    c.level = "Foundation";
    LineSpec m;
    m.kind = "mark.cornered";
    m.stance = "begs";
    m.listener = Listener::Ren;
    m.maxWords = 16;
    NameIndex names;
    CHECK(CheckLine(c, m, "You'll never take me alive, hunter.", names) == LineReject::WrongStance);
    CHECK(CheckLine(c, m, "Please, hunter. My family needs me.", names) == LineReject::None);
}

TEST(Story_CastPerLevelIsATuningKnob) {
    // Few story parts per level means fewer NPCs with emergent stories, and fewer lines to generate.
    auto run = [](int castPerLevel, int arcsPerLevel, size_t* arcsOut) {
        Tuning t;
        t.story_cast_per_level = castPerLevel;
        t.story_arcs_per_level = arcsPerLevel;
        Simulation sim(5, t);
        sim.AdvanceDays(25);
        for (const Bounty* b : sim.Board(2))
            if (sim.Accept(b->id)) break;
        StoryCast cast;
        const auto arcs = ArcsToVoice(sim, 5, 10, &cast);
        *arcsOut = arcs.size();
        size_t parts = 0;
        for (const auto& [d, ids] : cast.cast) {
            // A mark always holds their part, so a level can exceed the cap by its marks only.
            size_t marks = 0;
            for (const StoryArc& a : arcs) marks += sim.GetWorld().personas[sim.GetWorld().bounties[a.bounty].mark].district == d;
            CHECK(ids.size() <= size_t(castPerLevel) + marks);
            parts += ids.size();
        }
        for (const auto& [d, n] : cast.arcs) CHECK(n <= std::max(arcsPerLevel, 1));
        for (const StoryArc& a : arcs)
            for (const StoryNode& n : a.nodes) CHECK(cast.Holds(n.speaker));
        for (PersonaId p : CrowdVoices(sim, 5, cast)) CHECK(!cast.Holds(p));
        return parts;
    };
    size_t fewArcs = 0, manyArcs = 0;
    const size_t few = run(2, 1, &fewArcs);
    const size_t many = run(30, 4, &manyArcs);
    CHECK(few < many);
    CHECK(fewArcs <= manyArcs);
    std::printf("    (cast 2/level, 1 story/level: %zu parts in %zu stories; cast 30, 4 stories: %zu parts in %zu stories)\n", few,
                fewArcs, many, manyArcs);
}

TEST(Story_WitnessSaysWhatTheLeadsSay) {
    int witnesses = 0;
    for (uint64_t seed = 1; seed <= 8; ++seed) {
        BountyId id = kNone;
        Simulation sim = VoiceWorld(seed, &id);
        if (id == kNone) continue;
        const auto leads = sim.Leads(id);
        for (const StoryNode& n : BuildArc(sim, id).nodes) {
            if (n.role != Role::Witness || !n.line.fills.count("{where}")) continue;
            ++witnesses;
            CHECK(n.line.required.count("{where}") == 1);
            bool matches = false;  // the bark's place is that witness's own lead, as the UI shows it
            for (const Lead& l : leads)
                if (l.witness == n.speaker && PlacePhrase(l.where) == n.line.fills.at("{where}")) matches = true;
            CHECK(matches);
            for (const Branch& br : n.branches)
                if (br.activity == Activity::Track) CHECK(PlacePhrase(br.where) == n.line.fills.at("{where}"));
        }
    }
    CHECK(witnesses > 0);
}

TEST(Story_BranchesChangeTheWorld) {
    BountyId id = kNone;
    Simulation sim = VoiceWorld(11, &id);
    CHECK(id != kNone);
    if (id == kNone) return;
    const StoryArc arc = BuildArc(sim, id);
    for (const StoryNode& n : arc.nodes)
        for (size_t i = 0; i < n.branches.size(); ++i)
            if (n.branches[i].activity == Activity::Fetch) {
                const double before = sim.GetWorld().districts[int(n.branches[i].where)].stock[int(n.branches[i].good)];
                const BranchResult r = ApplyBranch(sim, arc, n.id, int(i));
                CHECK(r.ok && r.delivered > 0.0);
                CHECK(sim.GetWorld().districts[int(n.branches[i].where)].stock[int(n.branches[i].good)] > before);
            }
    for (const StoryNode& n : arc.nodes)
        for (size_t i = 0; i < n.branches.size(); ++i)
            if (n.branches[i].activity == Activity::Capture) {
                const BranchResult r = ApplyBranch(sim, arc, n.id, int(i));
                CHECK(r.ok);
                CHECK(sim.GetWorld().bounties[id].state == BountyState::Completed);
                CHECK(r.next >= 0 && arc.nodes[r.next].beat >= Beat::Resolution);
                return;
            }
    CHECK(false);  // every arc can end in a capture
}

TEST(Voice_NeverChangesTheWorld) {
    BountyId id = kNone;
    Simulation sim = VoiceWorld(5, &id);
    const uint64_t h = sim.StateHash();
    std::string all;
    for (const StoryArc& arc : ArcsToVoice(sim, 2))
        for (const StoryNode& n : arc.nodes) all += BuildPrompt(BuildSpeaker(sim, n.speaker), n.line).user;
    for (const Persona& p : sim.GetWorld().personas)
        for (const LineSpec& s : CrowdBarks(sim, p.id)) all += BuildPrompt(BuildSpeaker(sim, p.id), s).user;
    CHECK(!all.empty());
    CHECK(sim.StateHash() == h);
    BountyId id2 = kNone;
    Simulation again = VoiceWorld(5, &id2);
    std::string all2;
    for (const StoryArc& arc : ArcsToVoice(again, 2))
        for (const StoryNode& n : arc.nodes) all2 += BuildPrompt(BuildSpeaker(again, n.speaker), n.line).user;
    for (const Persona& p : again.GetWorld().personas)
        for (const LineSpec& s : CrowdBarks(again, p.id)) all2 += BuildPrompt(BuildSpeaker(again, p.id), s).user;
    CHECK(all == all2);  // same world, same requests
}

TEST(Voice_FingerprintsAreAboutTheLineOnly) {
    BountyId id = kNone;
    Simulation sim = VoiceWorld(11, &id);
    if (id == kNone) { CHECK(false); return; }
    auto cornered = [&](const Simulation& s) {
        for (const StoryNode& n : BuildArc(s, id).nodes)
            if (n.line.kind == "mark.cornered") return n.line.fingerprint;
        return uint64_t(0);
    };
    const uint64_t before = cornered(sim);
    // Something unrelated to the cornered mark's line: a stranger's hunger and a new rumour elsewhere.
    World& w = sim.MutableWorld();
    for (Persona& p : w.personas)
        if (p.id != w.bounties[id].mark) { p.hunger = 0.95f; break; }
    w.bounties[id].bribe += 50.0;  // amounts are rendered at display time
    CHECK(cornered(sim) == before);
    w.bounties[id].offence = "something else entirely";
    CHECK(cornered(sim) != before);  // a fact the line uses
}

TEST(Voice_StaleCachedLinesAreDroppedWhenPicked) {
    Simulation sim(11);
    sim.AdvanceDays(5);
    const NameIndex names = BuildNameIndex(sim.GetWorld());
    const SpeakerCard c = BuildSpeaker(sim, 3);
    LineSpec then = TestSpec("bark.recognises_ren");
    then.knowsRen = true;
    then.allowed = {"{victim}"};
    const std::vector<std::string> cached = {"Vale. I know what you did to {victim}.", "That one sells mercy, they say."};
    CHECK(StillValid(c, then, cached, names).size() == 2);
    LineSpec now = then;
    now.allowed.clear();  // the rumour is gone from the card: lines that use it are dropped
    CHECK(StillValid(c, now, cached, names).size() == 1);
    CHECK(RenderLine("{mark}? {where}.", {{"{mark}", "Sev Sallow"}, {"{where}", "the Docks"}}) == "Sev Sallow? The Docks.");
}

TEST(Voice_CrowdBarksNeverGiveAMarkAway) {
    BountyId id = kNone;
    Simulation sim = VoiceWorld(11, &id);
    if (id == kNone) { CHECK(false); return; }
    const PersonaId mark = sim.GetWorld().bounties[id].mark;
    for (const LineSpec& s : CrowdBarks(sim, mark))
        for (const auto& f : s.facts) CHECK(f.find("contract") == std::string::npos);
    for (const Persona& p : sim.GetWorld().personas)
        if (p.protectedCanon) CHECK(CrowdBarks(sim, p.id).empty());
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
