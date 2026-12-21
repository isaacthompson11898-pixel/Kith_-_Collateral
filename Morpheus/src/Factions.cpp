// Faction engine: dues, territory, cohesion, recruitment, emergent formation, fracture, succession,
// collapse, territorial disputes and sabotage. Factions form from shared grievances; none of it needs Ren.
#include "Systems.h"

#include <algorithm>
#include <cmath>

namespace morpheus {
namespace detail {

namespace {

std::string EmergentName(World& w, GrievanceCause cause, int detail, District d) {
    // Original names, built from the level and what the group formed around.
    static const char* levelWord[] = {"Foundation", "Undertrack", "Dockside", "Halo", "Glasswater"};
    const std::string lw = levelWord[int(d)];
    switch (cause) {
    case GrievanceCause::Shortage:
        if (detail == int(Good::Water)) return lw + " Water Commons";
        if (detail == int(Good::Food)) return lw + " Bread Circle";
        return lw + " Supply Committee";
    case GrievanceCause::Hoarding: return w.rng.Chance(0.5) ? "the Fair Measure League" : lw + " Price Watch";
    case GrievanceCause::Debt: return lw + " Unbonded";
    case GrievanceCause::Faction: return lw + " Watch";
    case GrievanceCause::None: break;
    }
    return lw + " Society";
}

std::string Ideology(GrievanceCause cause) {
    switch (cause) {
    case GrievanceCause::Shortage: return "What keeps people alive belongs to everyone.";
    case GrievanceCause::Hoarding: return "Nobody profits from thirst.";
    case GrievanceCause::Debt: return "No one should be owned for what they owe.";
    case GrievanceCause::Faction: return "We protect our own streets.";
    case GrievanceCause::None: break;
    }
    return "Strength in numbers.";
}

bool CauseStillActive(const World& w, const Faction& f) {
    const DistrictState& ds = w.D(f.home);
    switch (f.cause) {
    case GrievanceCause::Shortage: return ds.shortage[f.causeDetail];
    case GrievanceCause::Hoarding: return ds.shortage[int(Good::Water)] || ds.shortage[int(Good::Food)];
    default: return true;
    }
}

float LeaderScore(const Persona& p) { return p.traits.boldness + p.traits.sociability * 0.8f + p.traits.greed * 0.3f; }

void FormFactions(World& w) {
    const Tuning& t = w.tuning;
    for (int d = 0; d < kDistricts; ++d) {
        // Group unaffiliated, aggrieved residents by what they are angry about.
        std::map<std::pair<int, int>, std::vector<PersonaId>> groups;
        for (const Persona& p : w.personas) {
            if (!p.AtLarge() || int(p.district) != d || p.cause == GrievanceCause::None || p.protectedCanon) continue;
            if (p.grievance < t.grievance_agitate_threshold) continue;
            // Members of the Hand and the Cartel stay put; members of weak factions can defect.
            if (p.faction != kNone) {
                const Faction& f = w.factions[p.faction];
                if (f.canonical || f.cohesion > 0.4f) continue;
            }
            groups[{int(p.cause), p.causeDetail}].push_back(p.id);
        }
        for (auto& [key, group] : groups) {
            if (int(group.size()) < t.faction_min_founders) continue;
            const GrievanceCause cause = GrievanceCause(key.first);
            bool exists = false;
            for (const Faction& f : w.factions)
                if (f.alive && !f.canonical && f.home == District(d) && f.cause == cause && f.causeDetail == key.second) exists = true;
            if (exists) continue;

            PersonaId founder = group[0];
            for (PersonaId id : group)
                if (LeaderScore(w.personas[id]) > LeaderScore(w.personas[founder])) founder = id;

            Faction f;
            f.id = FactionId(w.factions.size());
            f.name = EmergentName(w, cause, key.second, District(d));
            f.ideology = Ideology(cause);
            f.home = District(d);
            f.cause = cause;
            f.causeDetail = key.second;
            f.leader = founder;
            f.aggression = 0.15f + w.personas[founder].traits.temper * 0.4f;
            f.ambition = w.personas[founder].traits.boldness;
            f.cohesion = 0.6f;
            f.legitimacy = 0.3f;
            f.foundedShift = w.shift;
            // A group angry at hoarders or the Ledger starts hostile to whoever holds the level.
            for (const Faction& other : w.factions)
                if (other.alive && other.influence[d] > 0.2f) f.relations[other.id] = cause == GrievanceCause::Debt && other.id == w.ledger ? -0.6f : -0.1f;
            w.factions.push_back(f);
            Faction& nf = w.factions.back();

            for (PersonaId id : group) {
                Persona& p = w.personas[id];
                if (id == founder || w.rng.Chance(0.5 + p.traits.sociability * 0.3)) {
                    p.faction = nf.id;
                    p.notable = true;
                    Remember(w, p, id == founder ? MemoryKind::FoundedFaction : MemoryKind::JoinedFaction, founder, 0.5f);
                }
            }
            WorldEvent e;
            e.kind = EventKind::FactionFormed;
            e.scale = Scale::District;
            e.district = District(d);
            e.a = founder;
            e.faction = nf.id;
            e.magnitude = MemberCount(w, nf.id);
            // The storyline continues from whatever caused the anger.
            const DistrictState& ds = w.districts[d];
            if (cause == GrievanceCause::Shortage && ds.shortageEvent[key.second] != kNone) e.cause = ds.shortageEvent[key.second];
            if (cause == GrievanceCause::Hoarding) {
                for (int g = 0; g < 2; ++g)
                    if (ds.shortageEvent[g] != kNone) e.cause = ds.shortageEvent[g];
            }
            nf.origin = Emit(w, e);
        }
    }
}

void Recruit(World& w, Faction& f) {
    const Tuning& t = w.tuning;
    if (f.id == w.ledger || f.id == w.enforcers) return;  // recruit by job, not by grievance
    for (Persona& p : w.personas) {
        if (!p.AtLarge() || p.faction != kNone || p.protectedCanon) continue;
        bool aligned = false;
        if (!f.canonical) aligned = p.district == f.home && p.cause == f.cause && p.grievance > 0.3f;
        else if (f.id == w.quietHand) aligned = w.shift - p.lastOffenceShift < 4 * t.shifts_per_day && p.traits.loyalty > 0.4f;
        else aligned = f.influence[int(p.district)] > 0.3f && p.traits.greed > 0.6f && p.traits.temper > 0.5f;
        if (aligned && w.rng.Chance(t.faction_join_chance * (0.5 + f.cohesion))) {
            p.faction = f.id;
            Remember(w, p, MemoryKind::JoinedFaction, f.leader, 0.3f);
        }
    }
}

void Succession(World& w, Faction& f) {
    const Persona* leader = w.P(f.leader);
    if (leader && leader->AtLarge() && leader->faction == f.id) {
        f.leaderlessSinceShift = -1;
        return;
    }
    std::vector<PersonaId> members = Members(w, f.id);
    if (members.empty()) return;
    if (f.leaderlessSinceShift < 0) {
        f.leaderlessSinceShift = w.shift;
        WorldEvent e;
        e.kind = EventKind::Leaderless;
        e.scale = Scale::District;
        e.district = f.home;
        e.a = f.leader;
        e.faction = f.id;
        f.leaderlessEvent = Emit(w, e);
        // Two strong, close claimants -> a succession dispute (a contract opportunity).
        std::sort(members.begin(), members.end(), [&](PersonaId x, PersonaId y) {
            const float sx = LeaderScore(w.personas[x]), sy = LeaderScore(w.personas[y]);
            return sx != sy ? sx > sy : x < y;
        });
        if (members.size() >= 3 && LeaderScore(w.personas[members[0]]) - LeaderScore(w.personas[members[1]]) < 0.25f) {
            WorldEvent d;
            d.kind = EventKind::SuccessionDispute;
            d.scale = Scale::District;
            d.district = f.home;
            d.a = members[0];
            d.b = members[1];
            d.faction = f.id;
            d.cause = f.leaderlessEvent;
            w.personas[members[0]].notable = w.personas[members[1]].notable = true;
            f.leaderlessEvent = Emit(w, d);
            f.cohesion = std::max(0.0f, f.cohesion - 0.15f);
        }
        return;
    }
    if (w.shift - f.leaderlessSinceShift < w.tuning.succession_days * w.tuning.shifts_per_day) return;
    PersonaId best = members[0];
    for (PersonaId id : members)
        if (LeaderScore(w.personas[id]) > LeaderScore(w.personas[best])) best = id;
    f.leader = best;
    f.leaderlessSinceShift = -1;
    w.personas[best].notable = true;
    WorldEvent e;
    e.kind = EventKind::LeaderChosen;
    e.scale = Scale::District;
    e.district = f.home;
    e.a = best;
    e.faction = f.id;
    e.cause = f.leaderlessEvent;
    Emit(w, e);
}

void Fracture(World& w, FactionId fid) {
    Faction& f = w.factions[size_t(fid)];  // valid until the push_back below
    const Tuning& t = w.tuning;
    if (f.id == w.ledger) return;
    std::vector<PersonaId> members = Members(w, f.id);
    if (int(members.size()) < t.faction_fracture_min_members || f.cohesion > t.faction_fracture_cohesion) return;
    // A group whose cause is gone dissolves; it does not split. And a split needs time to settle.
    if (!f.canonical && !CauseStillActive(w, f)) return;
    if (w.shift - f.foundedShift < t.faction_fracture_cooldown_days * t.shifts_per_day) return;
    if (!w.rng.Chance(0.25)) return;
    PersonaId challenger = kNone;
    float best = -1.0f;
    for (PersonaId id : members) {
        if (id == f.leader || w.personas[id].protectedCanon) continue;
        const Persona& p = w.personas[id];
        const float s = p.traits.boldness * (1.0f - p.traits.loyalty) + p.traits.greed * 0.3f;
        if (s > best) { best = s; challenger = id; }
    }
    if (challenger == kNone) return;
    Faction nf;
    nf.id = FactionId(w.factions.size());
    {
        // "Varn's Water Commons": the splinter carries its founder's family name and the parent's cause.
        const std::string& full = w.personas[challenger].name;
        const std::string surname = full.substr(full.find(' ') == std::string::npos ? 0 : full.find(' ') + 1);
        std::string core = f.name.rfind("the ", 0) == 0 ? f.name.substr(4) : f.name;
        const size_t apos = core.find("'s ");
        if (apos != std::string::npos) core = core.substr(apos + 3);  // no "Kell's Varn's ..."
        nf.name = surname + "'s " + core;
    }
    nf.ideology = f.ideology;
    nf.home = w.personas[challenger].district;
    nf.cause = f.cause;
    nf.causeDetail = f.causeDetail;
    nf.leader = challenger;
    nf.aggression = std::min(1.0f, f.aggression + 0.15f);
    nf.ambition = w.personas[challenger].traits.boldness;
    nf.cohesion = 0.65f;
    nf.legitimacy = f.legitimacy * 0.5f;
    nf.splitFrom = f.id;
    nf.foundedShift = w.shift;
    nf.wealth = f.wealth * 0.3;
    f.wealth -= nf.wealth;
    const FactionId nid = nf.id;
    const FactionId parentId = f.id;
    w.factions.push_back(nf);  // invalidates f
    Faction& parent = w.factions[size_t(parentId)];
    Relation(w, nid, parent.id) = -0.6f;
    Relation(w, parent.id, nid) = -0.6f;
    for (PersonaId id : members) {
        Persona& p = w.personas[id];
        if (id == parent.leader) continue;
        const float toChallenger = p.ties.count(challenger) ? p.ties.at(challenger).affinity : 0.0f;
        const float toLeader = p.ties.count(parent.leader) ? p.ties.at(parent.leader).affinity : 0.0f;
        if (id == challenger || toChallenger > toLeader || (toChallenger == toLeader && w.rng.Chance(1.0 - p.traits.loyalty))) {
            p.faction = nid;
        }
    }
    parent.cohesion = std::min(1.0f, parent.cohesion + 0.2f);  // those who stayed are the loyal ones
    WorldEvent e;
    e.kind = EventKind::FactionFractured;
    e.scale = Scale::District;
    e.district = w.factions[size_t(nid)].home;
    e.a = challenger;
    e.faction = parent.id;
    e.faction2 = nid;
    e.cause = parent.origin;
    w.factions[size_t(nid)].origin = Emit(w, e);
}

void Disputes(World& w) {
    const Tuning& t = w.tuning;
    const size_t n = w.factions.size();
    for (size_t a = 0; a < n; ++a) {
        for (size_t b = a + 1; b < n; ++b) {
            Faction& fa = w.factions[a];
            Faction& fb = w.factions[b];
            if (!fa.alive || !fb.alive || int(a) == w.ledger || int(b) == w.ledger) continue;
            for (int d = 0; d < kDistricts; ++d) {
                const std::array<int, 3> key{int(a), int(b), d};
                const bool contested = fa.influence[d] > t.dispute_influence_threshold && fb.influence[d] > t.dispute_influence_threshold;
                float& rab = Relation(w, fa.id, fb.id);
                float& rba = Relation(w, fb.id, fa.id);
                auto it = w.disputes.find(key);
                if (!contested || rab > 0.1f) {
                    if (it != w.disputes.end()) w.disputes.erase(it);
                    continue;
                }
                if (it == w.disputes.end()) {
                    WorldEvent e;
                    e.kind = EventKind::TerritoryDispute;
                    e.scale = Scale::District;
                    e.district = District(d);
                    e.faction = fa.id;
                    e.faction2 = fb.id;
                    e.cause = fb.splitFrom == fa.id || fa.splitFrom == fb.id ? std::max(fa.origin, fb.origin) : kNone;
                    it = w.disputes.emplace(key, Emit(w, e)).first;
                }
                rab = std::max(-1.0f, rab - 0.02f);
                rba = std::max(-1.0f, rba - 0.02f);
                // Clashes between members on the contested level.
                if (w.rng.Chance(t.dispute_violence_chance * (fa.aggression + fb.aggression))) {
                    std::vector<PersonaId> ma, mb;
                    for (const Persona& p : w.personas) {
                        if (!p.AtLarge() || int(p.district) != d) continue;
                        if (p.faction == fa.id) ma.push_back(p.id);
                        if (p.faction == fb.id) mb.push_back(p.id);
                    }
                    if (!ma.empty() && !mb.empty()) {
                        const bool aStarts = fa.aggression + float(w.rng.Unit()) * 0.3f > fb.aggression + float(w.rng.Unit()) * 0.3f;
                        if (aStarts) FactionClash(w, w.rng.Pick(ma), w.rng.Pick(mb), it->second);
                        else FactionClash(w, w.rng.Pick(mb), w.rng.Pick(ma), it->second);
                    }
                }
            }
        }
    }
}

void Sabotage(World& w) {
    const Tuning& t = w.tuning;
    for (Persona& p : w.personas) {
        if (!p.AtLarge() || p.faction == kNone || p.protectedCanon) continue;
        const Faction& f = w.factions[p.faction];
        if (f.aggression < float(t.sabotage_min_aggression) || p.traits.empathy > 0.4f) continue;
        if (!w.rng.Chance(t.sabotage_chance * f.aggression)) continue;
        // Hit a level an enemy holds.
        for (int d = 0; d < kDistricts; ++d) {
            DistrictState& ds = w.districts[d];
            if (!ds.purifierOnline || d == int(f.home)) continue;
            FactionId holder = kNone;
            for (const Faction& o : w.factions)
                if (o.alive && o.id != f.id && o.influence[d] > 0.3f && f.relations.count(o.id) && f.relations.at(o.id) < -0.2f) holder = o.id;
            if (holder == kNone) continue;
            ds.purifierOnline = false;
            ds.purifierCondition = std::min(ds.purifierCondition, 0.3);
            ds.purifierSaboteur = p.id;
            p.notable = true;
            p.lastOffenceShift = w.shift;
            WorldEvent s;
            s.kind = EventKind::Sabotage;
            s.scale = Scale::District;
            s.district = District(d);
            s.a = p.id;
            s.faction = f.id;
            s.faction2 = holder;
            const EventId se = Emit(w, s);
            WorldEvent e;
            e.kind = EventKind::PurifierFailed;
            e.scale = Scale::District;
            e.district = District(d);
            e.a = p.id;
            e.cause = se;
            ds.purifierFailureEvent = Emit(w, e);
            break;
        }
    }
}

} // namespace

void TickFactions(World& w) {
    const Tuning& t = w.tuning;
    FormFactions(w);
    const size_t n = w.factions.size();
    for (size_t i = 0; i < n; ++i) {
        if (!w.factions[i].alive) continue;
        Faction& f = w.factions[i];
        // Dues and territory.
        std::array<int, kDistricts> present{};
        int members = 0;
        for (Persona& p : w.personas) {
            if (!p.AtLarge() || p.faction != f.id) continue;
            ++members;
            ++present[int(p.district)];
            const double dues = std::min(p.credits, t.faction_dues_per_member_day);
            p.credits -= dues;
            f.wealth += dues;
        }
        for (int d = 0; d < kDistricts; ++d) {
            const float target = std::min(1.0f, float(present[d] * t.faction_influence_per_member));
            if (f.influence[d] < target) f.influence[d] = std::min(target, f.influence[d] + 0.05f);
            else if (!f.canonical || present[d] > 0) f.influence[d] = std::max(target, f.influence[d] - float(t.faction_influence_decay));
            else f.influence[d] = std::max(0.0f, f.influence[d] - float(t.faction_influence_decay) * 0.2f);  // authored hold lingers
        }
        // Cohesion: a present leader binds; a lost cause or a missing leader frays.
        const Persona* leader = w.P(f.leader);
        const bool led = leader && leader->AtLarge() && leader->faction == f.id;
        float drift = float(t.faction_cohesion_drift);
        if (led) f.cohesion += drift * ((leader->traits.sociability + leader->traits.boldness) - 0.9f);
        else f.cohesion -= drift * 2.0f;
        if (!f.canonical && !CauseStillActive(w, f)) f.cohesion -= drift * float(t.faction_lost_cause_decay);
        f.cohesion = std::clamp(f.cohesion, 0.0f, 1.0f);

        Recruit(w, f);
        Succession(w, f);
        Fracture(w, FactionId(i));

        Faction& g = w.factions[i];  // Fracture may have grown the vector
        if (!g.canonical) {
            g.zeroMemberDays = members <= 1 ? g.zeroMemberDays + 1 : 0;
            if (g.zeroMemberDays >= 3 || g.cohesion <= 0.02f) {
                g.alive = false;
                for (Persona& p : w.personas)
                    if (p.faction == g.id) p.faction = kNone;
                WorldEvent e;
                e.kind = EventKind::FactionCollapsed;
                e.scale = Scale::District;
                e.district = g.home;
                e.faction = g.id;
                e.cause = g.origin;
                Emit(w, e);
            }
        }
    }
    Disputes(w);
    Sabotage(w);
}

} // namespace detail
} // namespace morpheus
