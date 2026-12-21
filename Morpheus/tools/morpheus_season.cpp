// morpheus_season: the text test for wards and promotion (STREAMING.md build order step 2).
//
// Runs a season headless with a scripted Ren. Each day he walks one ward, deals with people in the crowd
// (scans, questions, the odd fight or favour), talks to a resident, and takes and closes contracts. The
// tool then checks what the plan promises:
//   - promotions stay inside the per-ward and city budgets, and refused ones still reach the sim;
//   - forgotten promoted residents fade, and come back as the same person when met again;
//   - stories cast people Ren knows first: witnesses, the local on a cold trail, and the next-story order;
//   - the same seed and script give the same world, line for line.
// Exit code 0 when every check holds, 1 otherwise; a path the script never reached is printed as a note. --quiet prints only the summary.

#include "morpheus/Simulation.h"
#include "morpheus/Story.h"
#include "morpheus/Wards.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace morpheus;

namespace {

struct Args {
    uint64_t seed = 7;
    int days = 90, levels = 2;
    bool quiet = false;
};

struct Stats {
    // Promotion
    int attempts = 0, promoted = 0, again = 0, revived = 0, crowdOnly = 0, wardBudget = 0, poolEmpty = 0;
    int incidents = 0, faded = 0, overWardBudget = 0, poolNegative = 0, revivedAsStranger = 0;
    std::map<int, int> byWhy;
    // Stories
    int arcs = 0, witnessNodes = 0, knownWitnessNodes = 0, arcsWithKnownLead = 0, knownSkipped = 0;
    int coldNodes = 0, knownCold = 0, coldWithKnownLocal = 0, coldMissedKnown = 0;
    int skeletonChecks = 0, skeletonsWithKnown = 0, skeletonOrderBroken = 0, gossipWards = 0, gossipLines = 0;
    // The world at the end
    int residents = 0, promotedAtLarge = 0, promotedFaded = 0, promotedInStories = 0;
    uint64_t hash = 0;
    std::vector<std::string> failures;
    std::vector<std::string> notes;  // a path the script didn't reach: not a failure, but the check proved nothing
};

bool Knows(const World& w, PersonaId id) {
    const Persona* p = w.P(id);
    return p && (p->promoted || p->lastRenContactShift > -100000);
}
bool Speakable(const World& w, PersonaId id) {
    const Persona* p = w.P(id);
    return p && p->AtLarge() && !p->protectedCanon;
}

std::string Who(const World& w, PersonaId id) {
    const Persona* p = w.P(id);
    if (!p) return "-";
    const Ward* wd = w.W(p->ward);
    return p->name + " (" + ToString(p->job) + (wd ? ", " + wd->code : std::string()) + ")";
}

/** Did this story cast the people Ren knows first? */
void CheckArc(const Simulation& sim, BountyId id, Stats& s, std::ostringstream& log) {
    const World& w = sim.GetWorld();
    const StoryArc arc = BuildArc(sim, id);
    ++s.arcs;
    std::set<PersonaId> inArc, witnesses;
    for (const StoryNode& n : arc.nodes) inArc.insert(n.speaker);
    for (const StoryNode& n : arc.nodes)
        if (n.role == Role::Witness && n.stance != "cold") witnesses.insert(n.speaker);

    // Witnesses: known lead witnesses before anyone else, up to the cap.
    std::set<PersonaId> knownLeads;
    for (const Lead& l : sim.Leads(id))
        if (Knows(w, l.witness) && Speakable(w, l.witness)) knownLeads.insert(l.witness);
    int known = 0;
    for (PersonaId p : witnesses) known += Knows(w, p);
    s.witnessNodes += int(witnesses.size());
    s.knownWitnessNodes += known;
    if (!knownLeads.empty()) ++s.arcsWithKnownLead;
    const bool hasStranger = int(witnesses.size()) > known;
    for (PersonaId p : knownLeads)
        if (!inArc.count(p) && hasStranger) {
            ++s.knownSkipped;
            s.failures.push_back("contract " + std::to_string(id) + ": known witness " + Who(w, p) + " left out for a stranger");
        }

    // Cold trails: the local is someone Ren knows in the lead's ward, when there is one.
    for (const StoryNode& n : arc.nodes)
        for (const Branch& b : n.branches) {
            if (!b.coldTrail || b.next < 0 || arc.nodes[b.next].stance != "cold") continue;
            const PersonaId local = arc.nodes[b.next].speaker;
            ++s.coldNodes;
            const bool localKnown = Knows(w, local);
            s.knownCold += localKnown;
            bool knownThere = false;
            for (const Persona& p : w.personas)
                if (p.id != local && p.ward == b.ward && p.district == b.where && Knows(w, p.id) && Speakable(w, p.id) &&
                    !inArc.count(p.id))
                    knownThere = true;
            if (knownThere || localKnown) ++s.coldWithKnownLocal;
            if (knownThere && !localKnown) {
                ++s.coldMissedKnown;
                s.failures.push_back("contract " + std::to_string(id) + ": cold-trail local " + Who(w, local) +
                                     " is a stranger, but Ren knows someone in that ward");
            }
        }
    int promotedHere = 0;
    for (PersonaId p : inArc) promotedHere += w.P(p) && w.P(p)->promoted;
    s.promotedInStories += promotedHere;
    log << "    story: " << ToString(arc.theme) << ", " << arc.nodes.size() << " nodes, witnesses " << witnesses.size()
        << " (" << known << " known, " << knownLeads.size() << " known in leads), promoted people in it " << promotedHere << "\n";
}

void CheckSkeletons(const Simulation& sim, int levels, Stats& s, std::ostringstream& log, int day) {
    const auto sk = Skeletons(sim, levels);
    ++s.skeletonChecks;
    bool seenUnknown = false;
    int withKnown = 0;
    for (const StorySkeleton& k : sk) {
        if (k.knownToRen > 0) {
            ++withKnown;
            if (seenUnknown) {
                ++s.skeletonOrderBroken;
                s.failures.push_back("day " + std::to_string(day) + ": a skeleton with people Ren knows ranks below one without");
            }
        } else {
            seenUnknown = true;
        }
    }
    s.skeletonsWithKnown += withKnown;
    if (!sk.empty()) {
        const World& w = sim.GetWorld();
        log << "    next stories: " << sk.size() << " simmering, " << withKnown << " with people Ren knows; top: "
            << w.personas[sk[0].mark].name << " (" << ToString(sk[0].theme) << ", known " << sk[0].knownToRen << ")\n";
    }
}

Stats RunSeason(const Args& a, std::string* text) {
    Stats s;
    std::ostringstream log;
    Simulation sim(a.seed);
    const World& w = sim.GetWorld();
    const Tuning& t = w.tuning;

    std::vector<WardId> populated, crowdOnly;
    for (const Ward& wd : w.wards) {
        if (int(wd.level) >= a.levels || wd.outskirts) continue;
        (wd.populated ? populated : crowdOnly).push_back(wd.id);
    }
    log << "Season: seed " << a.seed << ", " << a.days << " days, " << a.levels << " levels, " << populated.size()
        << " populated wards, " << crowdOnly.size() << " crowd-only wards on the route\n"
        << "Budgets: " << t.promotions_per_ward_shift << " per ward per shift, pool " << t.promotions_pool << " (+"
        << t.promotions_pool_refill << "/day), fade after " << t.resident_forget_days << " days\n";

    std::map<uint64_t, PersonaId> firstId;       // crowd key -> who they became the first time
    std::map<std::pair<int, WardId>, int> perShift;
    BountyId open = kNone;
    const Interaction kinds[] = {Interaction::Scanned, Interaction::Questioned, Interaction::Witnessed};

    for (int day = 0; day < a.days; ++day) {
        // The route: a populated ward each day, a crowd-only one every fifth day. Each ward comes round again
        // every few days, and Ren stays away from some long enough for people there to fade.
        const bool crowdDay = day % 5 == 4 && !crowdOnly.empty();
        const WardId ward = crowdDay ? crowdOnly[(day / 5) % crowdOnly.size()]
                                     : populated[(day * 3 + day / 12) % populated.size()];
        const Ward& wd = *w.W(ward);
        log << "Day " << day + 1 << ": " << WardName(wd) << " [" << wd.code << "]\n";

        int fadedBefore = 0;
        for (const Persona& p : w.personas) fadedBefore += p.life == LifeState::Faded;

        for (int shift = 0; shift < 4; ++shift) {
            if (shift == 1 || shift == 2) {
                // Ren works the street: a few people from a small set of crowd spots, so faces come round again.
                for (int i = 0; i < 3; ++i) {
                    const uint32_t slot = uint32_t((day * 5 + shift * 3 + i * 7) % 12);
                    Interaction why = kinds[(day + i) % 3];
                    if (i == 2 && day % 7 == 3) why = Interaction::Violence;
                    if (i == 0 && day % 4 == 1) why = Interaction::Helped;
                    const CrowdMember c = sim.CrowdAt(ward, slot);
                    const int poolBefore = w.promotionsPool;
                    const bool wasFaded = c.promoted != kNone && w.personas[c.promoted].life == LifeState::Faded;
                    const PromoteResult r = sim.Promote(ward, slot, why);
                    ++s.attempts;
                    ++s.byWhy[int(why)];
                    if (r.ok && !r.known) {
                        ++s.promoted;
                        firstId[c.key] = r.id;
                        ++perShift[{w.shift, ward}];
                        log << "  promoted: " << c.scanLabel << " -> " << Who(w, r.id) << " (" << ToString(why) << ")\n";
                    } else if (r.ok && poolBefore != w.promotionsPool) {
                        ++s.revived;
                        if (!wasFaded || r.id != c.promoted) {
                            s.failures.push_back("day " + std::to_string(day + 1) + ": " + Who(w, r.id) +
                                                 " came back to the crowd without having faded");
                        }
                        ++perShift[{w.shift, ward}];
                        if (firstId.count(c.key) && firstId[c.key] != r.id) ++s.revivedAsStranger;
                        log << "  came back: " << Who(w, r.id) << " remembers Ren (" << ToString(why) << ")\n";
                    } else if (r.ok) {
                        ++s.again;
                    } else {
                        if (r.error == "crowd_only_ward") ++s.crowdOnly;
                        else if (r.error == "ward_budget") ++s.wardBudget;
                        else if (r.error == "pool_empty") ++s.poolEmpty;
                        s.incidents += r.event != kNone;
                    }
                    if (w.promotionsPool < 0) ++s.poolNegative;
                }
                // And talks to someone who lives there.
                const auto res = sim.WardResidents(ward);
                if (!res.empty()) sim.Interact(res[size_t(day + shift) % res.size()], Interaction::Questioned);
            }
            if (shift == 3) {
                // Contracts: take the best on the board, question the first witness, close it the next day.
                if (open != kNone) {
                    const Outcome outcomes[] = {Outcome::CapturedAlive, Outcome::CapturedAlive, Outcome::Killed, Outcome::Escaped};
                    const ResolveResult rr = sim.Resolve(open, outcomes[day % 4]);
                    log << "  closed contract " << open << ": " << ToString(outcomes[day % 4]) << ", paid " << int(rr.payout) << "\n";
                    open = kNone;
                } else {
                    const Bounty* best = nullptr;
                    for (const Bounty* b : sim.Board(a.levels))
                        if (b->state == BountyState::Posted && (!best || b->payAlive > best->payAlive)) best = b;
                    if (best && sim.Accept(best->id)) {
                        open = best->id;
                        log << "  took contract " << open << " on " << w.personas[best->mark].name << "\n";
                        CheckArc(sim, open, s, log);
                        const auto leads = sim.Leads(open);
                        if (!leads.empty()) sim.Interact(leads[0].witness, Interaction::Questioned);
                    }
                }
                if (day % 3 == 2) CheckSkeletons(sim, a.levels, s, log, day + 1);
                // Gossip in the ward Ren is in.
                const auto gossip = GossipBarks(sim, ward, a.levels);
                if (!gossip.empty()) {
                    ++s.gossipWards;
                    s.gossipLines += int(gossip.size());
                }
            }
            sim.AdvanceShift();
        }
        int fadedAfter = 0;
        for (const Persona& p : w.personas) fadedAfter += p.life == LifeState::Faded;
        if (fadedAfter > fadedBefore) log << "  " << fadedAfter - fadedBefore << " promoted resident(s) faded back into the crowd\n";
    }

    for (const auto& [key, n] : perShift)
        if (n > t.promotions_per_ward_shift) ++s.overWardBudget;
    for (const Persona& p : w.personas) {
        if (p.life == LifeState::Faded) ++s.promotedFaded;
        if (p.promoted && p.AtLarge()) ++s.promotedAtLarge;
        if (p.AtLarge() && p.ward != kNone) ++s.residents;
    }
    for (const WorldEvent& e : w.events) s.faded += e.kind == EventKind::Faded;
    s.hash = sim.StateHash();

    if (s.overWardBudget) s.failures.push_back("a ward promoted more than its budget in one shift");
    if (s.poolNegative) s.failures.push_back("the promotion pool went below zero");
    if (s.revivedAsStranger) s.failures.push_back("a faded resident came back as someone else");
    if (s.promoted == 0) s.failures.push_back("nobody was promoted");
    if (s.faded == 0) s.notes.push_back("nobody faded: the fade path wasn't exercised");
    if (s.revived == 0) s.notes.push_back("nobody came back: the revive path wasn't exercised");
    if (s.incidents < s.crowdOnly + s.wardBudget + s.poolEmpty) s.failures.push_back("a refused promotion left no incident");
    if (s.arcsWithKnownLead == 0) s.notes.push_back("no story had a known witness to pick: the known-first rule wasn't exercised");
    if (text) *text = log.str();
    return s;
}

int Usage() {
    std::fprintf(stderr, "usage: morpheus_season [--seed N] [--days N] [--levels N] [--quiet]\n");
    return 2;
}

} // namespace

int main(int argc, char** argv) {
    Args a;
    for (int i = 1; i < argc; ++i) {
        const std::string k = argv[i];
        const char* v = i + 1 < argc ? argv[i + 1] : nullptr;
        if (k == "--seed" && v) a.seed = std::strtoull(argv[++i], nullptr, 10);
        else if (k == "--days" && v) a.days = std::max(1, std::atoi(argv[++i]));
        else if (k == "--levels" && v) a.levels = std::clamp(std::atoi(argv[++i]), 1, 5);
        else if (k == "--quiet") a.quiet = true;
        else return Usage();
    }

    std::string text, again;
    Stats s = RunSeason(a, &text);
    const Stats s2 = RunSeason(a, &again);
    if (s2.hash != s.hash || again != text) s.failures.push_back("the same seed and script gave a different season");

    if (!a.quiet) std::printf("%s\n", text.c_str());
    std::printf("== Promotion ==\n");
    std::printf("  meaningful interactions %d (scanned %d, questioned %d, witnessed %d, violence %d, helped %d)\n", s.attempts,
                s.byWhy[int(Interaction::Scanned)], s.byWhy[int(Interaction::Questioned)], s.byWhy[int(Interaction::Witnessed)],
                s.byWhy[int(Interaction::Violence)], s.byWhy[int(Interaction::Helped)]);
    std::printf("  promoted %d, met again %d, faded %d, came back %d\n", s.promoted, s.again, s.faded, s.revived);
    std::printf("  refused: crowd-only ward %d, ward budget %d, pool empty %d (all left an incident: %s)\n", s.crowdOnly,
                s.wardBudget, s.poolEmpty, s.incidents >= s.crowdOnly + s.wardBudget + s.poolEmpty ? "yes" : "no");
    std::printf("  at the end: %d residents, %d promoted at large, %d faded\n", s.residents, s.promotedAtLarge, s.promotedFaded);
    std::printf("== Stories ==\n");
    std::printf("  stories checked %d; witnesses %d, %d of them people Ren knows\n", s.arcs, s.witnessNodes, s.knownWitnessNodes);
    std::printf("  stories with a known witness in the leads %d; known witnesses left out for a stranger %d\n", s.arcsWithKnownLead,
                s.knownSkipped);
    std::printf("  cold trails %d; local known to Ren %d; Ren knew someone there %d; missed %d\n", s.coldNodes, s.knownCold,
                s.coldWithKnownLocal, s.coldMissedKnown);
    std::printf("  promoted people holding story parts %d\n", s.promotedInStories);
    std::printf("  next-story checks %d; skeletons with people Ren knows %d; order broken %d\n", s.skeletonChecks,
                s.skeletonsWithKnown, s.skeletonOrderBroken);
    std::printf("  gossip heard in %d ward visits, %d lines\n", s.gossipWards, s.gossipLines);
    std::printf("== Replay ==\n  state hash %016llx, second run %s\n", (unsigned long long)s.hash,
                s2.hash == s.hash && again == text ? "identical" : "DIFFERENT");
    for (const std::string& n : s.notes) std::printf("  note: %s\n", n.c_str());
    if (s.failures.empty()) {
        std::printf("\nAll checks hold.\n");
        return 0;
    }
    std::printf("\n%zu check(s) failed:\n", s.failures.size());
    for (const std::string& f : s.failures) std::printf("  - %s\n", f.c_str());
    return 1;
}
