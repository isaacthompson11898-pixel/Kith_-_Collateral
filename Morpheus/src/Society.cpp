// Persona and relationship engines: each persona picks one action per shift from their drives;
// meetings move affinity and carry rumours (with decay, exaggeration and distortion).
#include "Systems.h"

#include <algorithm>
#include <cmath>

namespace morpheus {
namespace detail {

namespace {

enum class Act { Idle, Socialise, Steal, Assault, Agitate, Migrate, Vanish };

float Desperation(const World& w, const Persona& p) {
    const float debtPressure = w.tuning.default_grace_days > 0
                                   ? float(p.missedPayments) / float(w.tuning.default_grace_days) * 0.6f
                                   : 0.0f;
    return std::max(p.hunger, debtPressure);
}

PersonaId WorstRival(const World& w, const Persona& p, float* hate) {
    PersonaId best = kNone;
    *hate = 0.0f;
    for (const auto& [id, tie] : p.ties) {
        const Persona* o = w.P(id);
        if (!o || !o->AtLarge() || o->district != p.district) continue;
        if (-tie.affinity > *hate) { *hate = -tie.affinity; best = id; }
    }
    return best;
}

void Socialise(World& w, Persona& p) {
    // Mostly people they know on the same level, sometimes a stranger.
    std::vector<PersonaId> known;
    for (const auto& [id, tie] : p.ties) {
        const Persona* o = w.P(id);
        if (o && o->AtLarge() && o->district == p.district && tie.affinity > -0.2f) known.push_back(id);
    }
    PersonaId otherId = kNone;
    if (!known.empty() && w.rng.Chance(0.7)) otherId = w.rng.Pick(known);
    else {
        std::vector<PersonaId> pool = PickResidents(w, p.district, 1, p.id);
        if (!pool.empty()) otherId = pool[0];
    }
    Persona* o = w.P(otherId);
    if (!o) return;
    const float gain = float(w.tuning.socialise_affinity_gain) * (0.5f + p.traits.sociability);
    for (Persona* x : {&p, o}) {
        Persona* y = x == &p ? o : &p;
        auto it = x->ties.find(y->id);
        if (it == x->ties.end()) x->ties[y->id] = Tie{TieKind::Friend, gain};
        else it->second.affinity = std::min(1.0f, it->second.affinity + gain);
    }
    // Pass on what they believe. Both directions; each retelling loses fidelity.
    for (Persona* teller : {&p, o}) {
        Persona* listener = teller == &p ? o : &p;
        int told = 0;
        for (const auto& [rid, belief] : teller->beliefs) {
            if (told >= 2) break;
            if (!w.rng.Chance(w.tuning.rumour_share_chance)) continue;
            Belief b = belief;
            b.fidelity *= float(w.tuning.rumour_fidelity_decay);
            const Rumour& r = w.rumours[rid];
            // People who hate Ren tell it worse: a capture becomes a killing (GDD: information can be
            // incomplete, outdated, exaggerated or deliberately false).
            if (r.subject == kRen && teller->grudgeRen > 0.3f && w.rng.Chance(w.tuning.rumour_distort_chance)) {
                b.distorted = true;
                b.intensity *= 1.3f;
            } else if (r.kind == RumourKind::Sighting && w.rng.Chance(w.tuning.rumour_distort_chance * 0.5)) {
                b.distorted = true;  // misremembered: the lead now points the wrong way
            }
            Hear(w, *listener, rid, b);
            ++told;
        }
    }
}

void Steal(World& w, Persona& p) {
    std::vector<PersonaId> pool = PickResidents(w, p.district, 3, p.id);
    PersonaId victimId = kNone;
    double most = 10.0;
    for (PersonaId id : pool)
        if (w.personas[id].credits > most && !w.personas[id].protectedCanon) { most = w.personas[id].credits; victimId = id; }
    Persona* v = w.P(victimId);
    if (!v) return;
    const double take = std::min(v->credits * 0.3, 40.0 + 120.0 * p.traits.greed);
    v->credits -= take;
    p.credits += take;
    p.lastOffenceShift = w.shift;
    if (!w.rng.Chance(w.tuning.offence_detect_chance)) return;  // got away with it
    Tie& t = v->ties[p.id];
    t.kind = TieKind::Rival;
    t.affinity = std::max(-1.0f, t.affinity - 0.5f);
    Remember(w, *v, MemoryKind::WasRobbed, p.id, -0.6f);
    p.notable = true;
    WorldEvent e;
    e.kind = EventKind::Theft;
    e.scale = Scale::Personal;
    e.district = p.district;
    e.a = p.id;
    e.b = v->id;
    e.faction = p.faction;
    e.magnitude = take;
    Emit(w, e);
}

void Assault(World& w, Persona& p, PersonaId targetId, EventId cause) {
    Persona* v = w.P(targetId);
    if (!v || !v->AtLarge()) return;
    p.lastOffenceShift = w.shift;
    p.notable = true;
    v->notable = true;
    const Faction* f = w.F(p.faction);
    const float aggression = f ? f->aggression : 0.2f;
    const bool lethal = !v->protectedCanon && p.traits.temper > 0.8f && w.rng.Chance(0.2 * aggression + 0.03);
    WorldEvent e;
    e.kind = lethal ? EventKind::Murder : EventKind::Assault;
    e.scale = lethal ? Scale::Local : Scale::Personal;
    e.district = p.district;
    e.a = p.id;
    e.b = v->id;
    e.faction = p.faction;
    e.faction2 = v->faction;
    e.cause = cause;
    const EventId ev = Emit(w, e);
    if (lethal) {
        RemoveFromPlay(w, v->id, LifeState::Dead);
        SpreadGrudge(w, v->id, p.id, 0.8f, ev);
    } else {
        Remember(w, *v, MemoryKind::WasAssaulted, p.id, -0.7f);
        Tie& t = v->ties[p.id];
        t.kind = TieKind::Rival;
        t.affinity = std::max(-1.0f, t.affinity - 0.5f);
    }
}

bool HardshipIsReal(const World& w, const Persona& p) {
    const DistrictState& ds = w.D(p.district);
    switch (p.cause) {
    case GrievanceCause::Shortage: return ds.shortage[std::clamp(p.causeDetail, 0, kGoods - 1)];
    case GrievanceCause::Hoarding: return ds.shortage[int(Good::Food)] || ds.shortage[int(Good::Water)];
    case GrievanceCause::Debt: return p.debt > 0;
    default: return false;
    }
}

void Agitate(World& w, Persona& p) {
    // Spread the grievance to neighbours who share the hardship. Agitation amplifies a real hardship;
    // it cannot keep a grievance alive after the cause is gone, and never pushes anyone past the agitator.
    if (!HardshipIsReal(w, p)) return;
    for (PersonaId id : PickResidents(w, p.district, 3, p.id)) {
        Persona& o = w.personas[id];
        if ((o.cause == GrievanceCause::None || o.cause == p.cause) && o.grievance < p.grievance) {
            o.grievance = std::min(p.grievance, o.grievance + 0.05f * (0.5f + p.traits.sociability));
            o.cause = p.cause;
            o.causeDetail = p.causeDetail;
        }
    }
}

void Migrate(World& w, Persona& p) {
    const District from = p.district;
    p.district = Adjacent(w, from);
    p.credits -= w.tuning.migrate_cost;
    Remember(w, p, MemoryKind::Moved, kNone, -0.2f);
    ++w.migrantsToday[int(from)];
}

void Vanish(World& w, Persona& p) {
    // Out of money, out of food, out of the city. Family notice.
    RemoveFromPlay(w, p.id, LifeState::Fled);
    bool family = false;
    for (const auto& [id, tie] : p.ties)
        if (tie.kind == TieKind::Family && w.P(id) && w.P(id)->AtLarge()) family = true;
    if (!family) return;
    WorldEvent e;
    e.kind = EventKind::Disappearance;
    e.scale = Scale::Local;
    e.district = p.district;
    e.a = p.id;
    Emit(w, e);
}

} // namespace

void TickPersonas(World& w) {
    const Tuning& t = w.tuning;
    const double perShift = 1.0 / std::max(1, t.shifts_per_day);
    const size_t count = w.personas.size();
    for (size_t i = 0; i < count; ++i) {
        Persona& p = w.personas[i];
        if (!p.AtLarge()) continue;
        const Traits& tr = p.traits;
        const float desperation = Desperation(w, p);
        float hate = 0.0f;
        const PersonaId rival = WorstRival(w, p, &hate);

        // Utility of each action; the noise term keeps people from being clockwork.
        double best = 1.0 + w.rng.Unit() * 0.3;  // idle: work, sleep, get by
        Act act = Act::Idle;
        auto consider = [&](Act a, double u) {
            u += w.rng.Unit() * 0.3;
            if (u > best) { best = u; act = a; }
        };
        consider(Act::Socialise, 0.55 + tr.sociability * 0.6);
        if (!p.protectedCanon) {
            const double steal = t.steal_desperation_weight * desperation * tr.boldness * (1.0 - tr.empathy);
            if (desperation > 0.2f) consider(Act::Steal, steal * 1.6);
            if (rival != kNone && hate > 0.4f) consider(Act::Assault, tr.temper * hate * 1.4);
            if (p.grievance > t.grievance_agitate_threshold && HardshipIsReal(w, p)) consider(Act::Agitate, p.grievance * (0.5 + tr.boldness));
            if (p.hunger > t.migrate_hunger_threshold && p.credits > t.migrate_cost)
                consider(Act::Migrate, p.hunger * (1.2 - tr.loyalty));
            if (p.hunger >= 1.0f && p.credits < t.migrate_cost) consider(Act::Vanish, 0.9 + (1.0 - tr.loyalty) * 0.4);
        }
        // Rare acts are rolled per shift so the world's pace does not depend on shifts_per_day.
        if ((act == Act::Steal || act == Act::Assault || act == Act::Vanish) && !w.rng.Chance(perShift * 1.5)) act = Act::Idle;
        // The Hand and the Cartel steal for a living, not only from need; so do a few loners.
        // Lower levels are lawless, so the bottom boards stay crowded with cheap marks (GDD board).
        if (act == Act::Idle && !p.protectedCanon) {
            const double lawless = t.Lawless(int(p.district) + 1);
            const bool gang = p.faction == w.quietHand || p.faction == w.ashgate;
            const bool loner = p.faction == kNone && tr.greed > 0.6f && tr.empathy < 0.4f;
            const double rate = gang ? t.crime_rate : (loner ? t.petty_crime_rate : 0.0);
            if (rate > 0.0 && w.rng.Chance(rate * lawless * perShift * (0.5 + tr.greed))) act = Act::Steal;
        }

        switch (act) {
        case Act::Idle: break;
        case Act::Socialise: Socialise(w, p); break;
        case Act::Steal: Steal(w, p); break;
        case Act::Assault: Assault(w, p, rival, kNone); break;
        case Act::Agitate: Agitate(w, p); break;
        case Act::Migrate: Migrate(w, p); break;
        case Act::Vanish: Vanish(w, p); break;
        }
    }

    // A wave of leavers is a district-scale event. Newcomers fill empty beds (population engine).
    if (w.IsDayStart()) {
        for (int d = 0; d < kDistricts; ++d) {
            if (int(Residents(w, District(d)).size()) >= t.personas_per_district || !w.rng.Chance(t.arrival_rate)) continue;
            const PersonaId id = SpawnPersona(w, District(d));
            for (PersonaId other : PickResidents(w, District(d), 2, id)) {
                const float a = float(w.rng.Uniform(0.1, 0.4));
                w.personas[id].ties[other] = Tie{TieKind::Friend, a};
                w.personas[other].ties[id] = Tie{TieKind::Friend, a};
            }
        }
        for (int d = 0; d < kDistricts; ++d) {
            if (w.migrantsToday[d] >= 4) {
                WorldEvent e;
                e.kind = EventKind::Migration;
                e.scale = Scale::District;
                e.district = District(d);
                e.magnitude = w.migrantsToday[d];
                for (int g = 0; g < kGoods; ++g)
                    if (w.districts[d].shortageEvent[g] != kNone) e.cause = w.districts[d].shortageEvent[g];
                Emit(w, e);
            }
            w.migrantsToday[d] = 0;
        }
    }
}

/** Exposed for faction clashes. */
void FactionClash(World& w, PersonaId attacker, PersonaId target, EventId cause) {
    if (Persona* p = w.P(attacker)) Assault(w, *p, target, cause);
}

} // namespace detail
} // namespace morpheus
