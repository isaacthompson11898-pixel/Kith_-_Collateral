// morpheus_cli: run the world headless and read what happened.
//   morpheus_cli [--seed N] [--days N] [--profile kith|sandbox|war|cosy] [--tuning file.json]
//                [--levels N] [--play] [--chronicle all|district|none] [--wards] [--dump-tuning]
// --play lets an automatic "Ren" take one contract a day on unlocked levels, so consequences show up.
#include "morpheus/Simulation.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

using namespace morpheus;

namespace {

DirectorConfig Profile(const std::string& name) {
    DirectorConfig c;
    c.profile = name;
    if (name == "sandbox") { c.conflict = 0.35; c.economy = 0.75; c.social = 0.65; c.exploration = 0.45; c.intensity = 0.4; }
    else if (name == "war") { c.conflict = 0.9; c.economy = 0.3; c.social = 0.4; c.exploration = 0.2; c.intensity = 0.85; }
    else if (name == "cosy") { c.conflict = 0.1; c.economy = 0.6; c.social = 0.8; c.exploration = 0.5; c.intensity = 0.15; }
    return c;  // "kith": the defaults
}

std::string Day(const World& w, int shift) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "day %3d.%d", shift / w.tuning.shifts_per_day + 1, shift % w.tuning.shifts_per_day + 1);
    return buf;
}

void PrintBoard(const Simulation& sim, int levels) {
    const World& w = sim.GetWorld();
    std::printf("\n== Ren's board (levels 1-%d) ==\n", levels);
    for (const Bounty* b : sim.Board(levels)) {
        const Persona& m = w.personas[b->mark];
        std::string frags;
        for (const Fragment& f : b->fragments) frags += (frags.empty() ? "" : ", ") + Describe(f);
        std::printf("  #%-3d %-14s %-20s %-18s %6.0f alive / %6.0f dead  [%s]  decoys %d%s\n", b->id, ToString(b->type),
                    m.name.c_str(), ToString(b->district), b->payAlive, b->payDead, frags.c_str(), b->decoys,
                    b->state == BountyState::Accepted ? "  (accepted)" : "");
        std::printf("        for: %s; requested by %s; effect: %s%s\n", b->offence.c_str(),
                    b->requesterFaction >= 0 ? w.factions[b->requesterFaction].name.c_str() : "?", b->worldEffect.c_str(),
                    b->bribe > 0 ? "; will offer a bribe" : "");
    }
}

void PrintEconomy(const World& w) {
    std::printf("\n== Levels ==\n  %-20s %8s %8s %8s %8s %8s  purifier  unrest  people\n", "", "food", "water", "meds", "parts", "chems");
    for (const DistrictState& d : w.districts) {
        int n = 0;
        for (const Persona& p : w.personas) n += p.AtLarge() && p.district == d.id;
        std::printf("  %-20s", ToString(d.id));
        for (int g = 0; g < kGoods; ++g) std::printf(" %7.1f%s", d.price[g], d.shortage[g] ? "!" : " ");
        std::printf("  %-8s %5.2f   %d\n", d.purifierOnline ? "online" : "DOWN", d.unrest, n);
    }
}

void PrintFactions(const Simulation& sim) {
    const World& w = sim.GetWorld();
    std::printf("\n== Factions ==\n");
    for (const Faction& f : w.factions) {
        int members = 0;
        for (const Persona& p : w.personas) members += p.AtLarge() && p.faction == f.id;
        const Persona* leader = w.P(f.leader);
        std::string terr;
        for (int d = 0; d < kDistricts; ++d)
            if (f.influence[d] >= 0.1f) {
                char buf[48];
                std::snprintf(buf, sizeof buf, "%s%s %.0f%%", terr.empty() ? "" : ", ", ToString(District(d)), f.influence[d] * 100);
                terr += buf;
            }
        char wealth[24];
        if (f.wealth > 1e8) std::snprintf(wealth, sizeof wealth, "%9s", "vast");
        else std::snprintf(wealth, sizeof wealth, "%9.0f", f.wealth);
        std::printf("  %-30s %s %3d members  cohesion %.2f  wealth %s  standing %+5.1f  leader %s%s\n    \"%s\"  territory: %s\n",
                    f.name.c_str(), f.canonical ? "[authored]" : (f.alive ? "[emergent]" : "[gone]    "), members, f.cohesion,
                    wealth, f.standingRen,
                    leader ? leader->name.c_str() : "-", leader && !leader->AtLarge() ? std::string(" (") .append(ToString(leader->life)).append(")").c_str() : "",
                    f.ideology.c_str(), terr.empty() ? "-" : terr.c_str());
    }
}

void PrintStorylines(const Simulation& sim, int top) {
    const World& w = sim.GetWorld();
    std::map<EventId, int> sizes;
    for (const WorldEvent& e : w.events)
        if (e.kind != EventKind::Genesis) ++sizes[e.thread];
    std::vector<std::pair<int, EventId>> order;
    for (auto [thread, n] : sizes)
        if (n >= 3) order.push_back({n, thread});
    std::sort(order.begin(), order.end(), [](auto a, auto b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
    std::printf("\n== Longest storylines (events linked by cause) ==\n");
    for (int i = 0; i < int(order.size()) && i < top; ++i) {
        std::printf("  -- storyline %d (%d events)\n", order[i].second, order[i].first);
        int shown = 0;
        for (const WorldEvent* e : sim.Thread(order[i].second)) {
            if (++shown > 14) { std::printf("     ...\n"); break; }
            std::printf("     %s  [%-8s] %s\n", Day(w, e->shift).c_str(), ToString(e->scale), e->text.c_str());
        }
    }
}

void PrintReputation(const Simulation& sim) {
    std::printf("\n== What each level thinks of Ren ==\n");
    for (int d = 0; d < kDistricts; ++d) {
        const Opinion o = sim.DistrictOpinionOfRen(District(d));
        std::printf("  %-20s heard of Ren: %3d  fear %.2f  respect %+.2f  grudge %.2f\n", ToString(District(d)), o.rumoursHeard, o.fear, o.respect, o.grudge);
    }
    const auto enc = sim.Encounters();
    if (!enc.empty()) {
        std::printf("  Coming for Ren:\n");
        for (const Encounter& e : enc) std::printf("    %s\n", e.why.c_str());
    }
}

// A stand-in player: takes the best-paying contract on an unlocked level and closes it with a
// spread of outcomes, so the chronicle shows consequences. It is a test driver, not a design.
void AutoPlay(Simulation& sim, int levels, int day) {
    const World& w = sim.GetWorld();
    const Bounty* best = nullptr;
    for (const Bounty* b : sim.Board(levels))
        if (b->state == BountyState::Posted && (!best || b->payAlive > best->payAlive)) best = b;
    if (!best) return;
    const BountyId id = best->id;
    const std::string name = w.personas[best->mark].name;
    sim.Accept(id);
    const auto leads = sim.Leads(id);
    const Outcome outcomes[] = {Outcome::CapturedAlive, Outcome::CapturedAlive, Outcome::Killed, Outcome::Escaped, Outcome::ReleasedForBribe};
    const Outcome o = outcomes[day % 5];
    const ResolveResult r = sim.Resolve(id, o);
    std::printf("  [Ren] day %3d: %s -> %s, paid %.0f%s (%zu leads, best %s)\n", day + 1, name.c_str(), ToString(o), r.payout,
                r.escapeFee > 0 ? (" , escape fee " + std::to_string(int(r.escapeFee))).c_str() : "", leads.size(),
                leads.empty() ? "-" : ToString(leads[0].where));
}

void PrintWards(const Simulation& sim, int levels) {
    const World& w = sim.GetWorld();
    std::printf("\n== Wards (populated first; residents, promoted) ==\n");
    for (int lv = 0; lv < levels; ++lv) {
        int total = 0, out = 0;
        for (const Ward& wd : w.wards) {
            if (int(wd.level) != lv) continue;
            ++total;
            out += wd.outskirts;
        }
        if (!total) continue;
        std::printf("  %s: %d wards, %d outskirts\n", ToString(District(lv)), total, out);
        for (int pass = 0; pass < 2; ++pass)
            for (const Ward& wd : w.wards) {
                if (int(wd.level) != lv || wd.populated != (pass == 0) || (pass == 1 && wd.outskirts)) continue;
                int promoted = 0;
                const std::vector<PersonaId> res = sim.WardResidents(wd.id);
                for (PersonaId id : res) promoted += w.P(id)->promoted;
                std::printf("    %-28s %-44s %4d bldg  %s", wd.code.c_str(), WardName(wd).c_str(), wd.buildings,
                            wd.populated ? "" : "crowd only");
                if (wd.populated) std::printf("%zu residents, %d promoted", res.size(), promoted);
                std::printf("\n");
            }
    }
    std::printf("  promotion pool %d\n", w.promotionsPool);
}

} // namespace

int main(int argc, char** argv) {
    uint64_t seed = 7;
    int days = 60;
    int levels = 5;
    bool play = false;
    std::string profile = "kith";
    std::string chronicle = "district";
    std::string tuningPath;
    bool dumpTuning = false;
    bool wards = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--seed") seed = std::strtoull(next().c_str(), nullptr, 10);
        else if (a == "--days") days = std::atoi(next().c_str());
        else if (a == "--levels") levels = std::clamp(std::atoi(next().c_str()), 1, 5);
        else if (a == "--profile") profile = next();
        else if (a == "--tuning") tuningPath = next();
        else if (a == "--chronicle") chronicle = next();
        else if (a == "--play") play = true;
        else if (a == "--dump-tuning") dumpTuning = true;
        else if (a == "--wards") wards = true;
        else {
            std::fprintf(stderr, "usage: morpheus_cli [--seed N] [--days N] [--profile kith|sandbox|war|cosy] [--tuning file] [--levels N] [--play] [--chronicle all|district|none] [--wards] [--dump-tuning]\n");
            return 2;
        }
    }
    Tuning tuning;
    if (!tuningPath.empty()) {
        std::ifstream in(tuningPath);
        std::stringstream ss;
        ss << in.rdbuf();
        std::string err;
        if (!in || !tuning.LoadJson(ss.str(), &err)) {
            std::fprintf(stderr, "tuning: %s\n", in ? err.c_str() : "cannot read file");
            return 1;
        }
    }
    if (dumpTuning) {
        std::printf("%s", tuning.ToJson().c_str());
        return 0;
    }

    Simulation sim(seed, tuning, Profile(profile));
    std::printf("Morpheus: seed %llu, %d days, profile %s%s\n", (unsigned long long)seed, days, profile.c_str(), play ? ", auto-play" : "");
    for (int d = 0; d < days; ++d) {
        sim.AdvanceDays(1);
        if (play) AutoPlay(sim, levels, d);
    }
    const World& w = sim.GetWorld();

    if (chronicle != "none") {
        std::printf("\n== Chronicle (%s scale and up) ==\n", chronicle == "all" ? "every" : "district");
        for (const WorldEvent& e : w.events) {
            if (chronicle != "all" && e.scale < Scale::District) continue;
            std::printf("  %s  [%-8s] %s\n", Day(w, e.shift).c_str(), ToString(e.scale), e.text.c_str());
        }
    }
    PrintEconomy(w);
    PrintFactions(sim);
    PrintStorylines(sim, 4);
    PrintBoard(sim, levels);
    PrintReputation(sim);
    if (wards) PrintWards(sim, levels);

    std::map<int, int> kinds;
    for (const WorldEvent& e : w.events) ++kinds[int(e.kind)];
    std::printf("\n== Event counts ==\n ");
    for (auto [k, n] : kinds) std::printf(" %s %d,", ToString(EventKind(k)), n);
    std::printf("\n  candidates refused:");
    for (auto [why, n] : w.directorState.rejected) std::printf(" %s %d,", ToString(Invalid(why)), n);
    int alive = 0;
    for (const Persona& p : w.personas) alive += p.AtLarge();
    std::printf("\n  people at large %d of %zu; contracts posted %zu; state hash %016llx\n", alive, w.personas.size(),
                w.bounties.size(), (unsigned long long)sim.StateHash());
    return 0;
}
