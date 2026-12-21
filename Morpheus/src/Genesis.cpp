// Genesis: population, the authored organisations, the named cast, and the starting economy.
#include "Systems.h"

#include <algorithm>
#include <cmath>

namespace morpheus {
namespace detail {

namespace {

// shortcut: content data in code; moves to DT_DistrictProfiles when the UE layer lands.
// Job mix per level, in Occupation order:
// Labourer, Grower, WaterTech, Medic, Mechanic, Chemist, Merchant, Fence, Clerk, Hunter, Enforcer.
// No Enforcers below the Docks (GDD World: "Foundation: no Enforcers").
const int kJobMix[kDistricts][int(Occupation::Count)] = {
    {30, 10, 5, 3, 8, 8, 8, 5, 3, 4, 0},   // Foundation
    {25, 8, 8, 3, 12, 6, 8, 5, 5, 4, 0},   // The Undertrack
    {25, 12, 5, 4, 12, 2, 14, 3, 6, 3, 6}, // Freightline Docks
    {15, 8, 5, 8, 6, 2, 20, 3, 15, 3, 8},  // Halo Row
    {8, 4, 5, 10, 5, 1, 15, 1, 30, 3, 10}, // Glasswater Exchange
};

Occupation RollJob(Rng& rng, District d) {
    int total = 0;
    for (int w : kJobMix[int(d)]) total += w;
    int r = rng.Range(0, total - 1);
    for (int i = 0; i < int(Occupation::Count); ++i) {
        r -= kJobMix[int(d)][i];
        if (r < 0) return Occupation(i);
    }
    return Occupation::Labourer;
}

float Trait(Rng& rng) {
    // Sum of two uniforms: most people are middling, a few are extreme.
    return float((rng.Unit() + rng.Unit()) * 0.5);
}

FactionId AddFaction(World& w, const std::string& name, const std::string& ideology, District home, float aggression,
                     float wealth, std::array<float, kDistricts> influence) {
    Faction f;
    f.id = FactionId(w.factions.size());
    f.name = name;
    f.ideology = ideology;
    f.canonical = true;
    f.home = home;
    f.aggression = aggression;
    f.ambition = 0.6f;
    f.cohesion = 0.7f;
    f.legitimacy = 0.5f;
    f.wealth = wealth;
    f.influence = influence;
    w.factions.push_back(f);
    return f.id;
}

} // namespace

int LevelJobWeight(District d, Occupation job) { return kJobMix[int(d)][int(job)]; }

PersonaId SpawnPersona(World& w, District d) {
    Persona p;
    p.id = PersonaId(w.personas.size());
    p.name = RandomName(w.rng);
    p.age = w.rng.Range(17, 70);
    p.district = d;
    p.job = RollJob(w.rng, d);
    p.traits = {Trait(w.rng), Trait(w.rng), Trait(w.rng), Trait(w.rng), Trait(w.rng), Trait(w.rng)};
    p.look.coatCut = uint8_t(w.rng.Range(0, 5));
    p.look.coatColour = uint8_t(w.rng.Range(0, 6));
    p.look.headgear = uint8_t(w.rng.Range(0, 6));
    p.look.gait = uint8_t(w.rng.Range(0, 5));
    p.look.implant = uint8_t(w.rng.Chance(0.6) ? 0 : w.rng.Range(1, 5));
    p.look.companion = uint8_t(w.rng.Chance(0.75) ? 0 : w.rng.Range(1, 4));
    const double levelMult = std::pow(w.tuning.wage_level_mult, int(d));
    p.credits = w.rng.Uniform(w.tuning.start_credits_min, w.tuning.start_credits_max) * levelMult;
    if (w.rng.Chance(w.tuning.ledger_debtor_share)) p.debt = w.rng.Uniform(w.tuning.debt_min, w.tuning.debt_max);
    w.personas.push_back(p);
    return p.id;
}

namespace {

struct CastMember {
    const char* name;
    District district;
    Occupation job;
    FactionId* faction;
    bool leads;
};

} // namespace

void Genesis(World& w) {
    const Tuning& t = w.tuning;

    // --- The authored organisations (GDD "Organisation contracts"; names are placeholders until N4) ---
    using A = std::array<float, kDistricts>;
    w.ledger = AddFaction(w, "the Ledger", "Every debt is paid.", District::Glasswater, 0.3f, 1e9f, A{0.1f, 0.1f, 0.1f, 0.1f, 0.2f});
    w.quietHand = AddFaction(w, "the Quiet Hand", "Take what is owed to you, quietly.", District::Foundation, 0.2f, 20000.0f, A{0.15f, 0.15f, 0.1f, 0.1f, 0.05f});
    w.ashgate = AddFaction(w, "the Ashgate Cartel", "The bottom belongs to whoever holds it.", District::Foundation, 0.7f, 30000.0f, A{0.5f, 0.4f, 0.05f, 0, 0});
    w.union_ = AddFaction(w, "the Freightline Union", "Nothing moves without us.", District::Docks, 0.4f, 40000.0f, A{0, 0.05f, 0.6f, 0.05f, 0});
    w.meridian = AddFaction(w, "Meridian Holdings", "Order is profitable.", District::Glasswater, 0.3f, 90000.0f, A{0, 0, 0.05f, 0.4f, 0.6f});
    w.enforcers = AddFaction(w, "the Enforcers", "The upper city stays clean.", District::Glasswater, 0.5f, 50000.0f, A{0, 0, 0.2f, 0.3f, 0.5f});
    Relation(w, w.ashgate, w.union_) = Relation(w, w.union_, w.ashgate) = -0.3f;
    Relation(w, w.quietHand, w.ledger) = Relation(w, w.ledger, w.quietHand) = -0.4f;
    Relation(w, w.meridian, w.ashgate) = Relation(w, w.ashgate, w.meridian) = -0.2f;
    Relation(w, w.enforcers, w.ashgate) = Relation(w, w.ashgate, w.enforcers) = -0.5f;
    Relation(w, w.enforcers, w.quietHand) = Relation(w, w.quietHand, w.enforcers) = -0.3f;
    Relation(w, w.meridian, w.enforcers) = Relation(w, w.enforcers, w.meridian) = 0.4f;

    // --- Population ---
    for (int d = 0; d < kDistricts; ++d) {
        w.districts[d].id = District(d);
        w.districts[d].backgroundPop = t.background_pop_per_district;
        for (int i = 0; i < t.personas_per_district; ++i) SpawnPersona(w, District(d));
    }

    // --- The named cast (GDD Story and characters). Protected: the simulation never removes them,
    //     and generated contracts never target them; their story contracts stay authored. ---
    const CastMember cast[] = {
        {"Matron Ossery", District::Glasswater, Occupation::Clerk, &w.ledger, true},
        {"Dex Harrow", District::Foundation, Occupation::Clerk, &w.ledger, false},
        {"Corvin Ash", District::Foundation, Occupation::Hunter, &w.ledger, false},
        {"Sela Quill", District::Foundation, Occupation::Fence, &w.quietHand, false},
        {"Brask", District::Foundation, Occupation::Merchant, &w.quietHand, false},
        {"Tamsin Kell", District::Undertrack, Occupation::Clerk, nullptr, false},
        {"Halvard Crane", District::Docks, Occupation::Merchant, &w.union_, false},
        {"Auden Pryce", District::HaloRow, Occupation::Clerk, &w.ledger, false},
    };
    for (const CastMember& c : cast) {
        Persona& p = w.personas[SpawnPersona(w, c.district)];
        p.name = c.name;
        p.job = c.job;
        p.debt = 0.0;
        p.protectedCanon = true;
        p.notable = true;
        if (c.faction) {
            p.faction = *c.faction;
            if (c.leads) w.factions[*c.faction].leader = p.id;
        }
    }

    // --- Faction membership by job and temperament ---
    for (Persona& p : w.personas) {
        if (p.faction != kNone) continue;
        const District d = p.district;
        if (p.job == Occupation::Hunter) p.faction = w.ledger;
        else if (p.job == Occupation::Enforcer) p.faction = w.enforcers;
        else if (p.job == Occupation::Fence && w.rng.Chance(0.7)) p.faction = w.quietHand;
        else if ((d == District::Foundation || d == District::Undertrack) && (p.job == Occupation::Chemist || p.traits.temper > 0.7f) && w.rng.Chance(0.6)) p.faction = w.ashgate;
        else if (d == District::Docks && (p.job == Occupation::Merchant || p.job == Occupation::Labourer || p.job == Occupation::Mechanic) && w.rng.Chance(0.4)) p.faction = w.union_;
        else if ((d == District::HaloRow || d == District::Glasswater) && (p.job == Occupation::Clerk || p.job == Occupation::Merchant) && w.rng.Chance(0.4)) p.faction = w.meridian;
        else if (p.traits.greed > 0.65f && p.traits.empathy < 0.4f && w.rng.Chance(0.25)) p.faction = w.quietHand;
    }
    // Leaders: the boldest, most sociable member of each organisation that has no authored leader.
    for (Faction& f : w.factions) {
        if (f.leader != kNone) continue;
        float best = -1.0f;
        for (const Persona& p : w.personas) {
            if (p.faction != f.id || p.protectedCanon) continue;
            const float score = p.traits.boldness + p.traits.sociability + p.traits.greed * 0.5f;
            if (score > best) { best = score; f.leader = p.id; }
        }
        if (f.leader != kNone) w.personas[f.leader].notable = true;
    }

    // --- Social network: households, then colleagues and friends ---
    std::vector<std::vector<PersonaId>> byDistrict(kDistricts);
    for (const Persona& p : w.personas) byDistrict[int(p.district)].push_back(p.id);
    for (int d = 0; d < kDistricts; ++d) {
        std::vector<PersonaId>& pool = byDistrict[d];
        if (pool.size() < 2) continue;
        // Families: consecutive pairs and triples within a level.
        for (size_t i = 0; i + 1 < pool.size(); i += size_t(w.rng.Range(2, 4))) {
            const size_t end = std::min(pool.size(), i + size_t(w.rng.Range(2, 3)));
            for (size_t x = i; x < end; ++x)
                for (size_t y = i; y < end; ++y)
                    if (x != y) w.personas[pool[x]].ties[pool[y]] = Tie{TieKind::Family, float(w.rng.Uniform(0.4, 0.95))};
        }
        for (PersonaId id : pool) {
            for (int k = 0; k < t.ties_per_persona; ++k) {
                const PersonaId other = pool[w.rng.Bounded(uint32_t(pool.size()))];
                if (other == id || w.personas[id].ties.count(other)) continue;
                const bool sameJob = w.personas[id].job == w.personas[other].job;
                const bool rival = w.rng.Chance(0.15);
                Tie tie;
                tie.kind = rival ? TieKind::Rival : (sameJob ? TieKind::Colleague : TieKind::Friend);
                tie.affinity = rival ? float(w.rng.Uniform(-0.8, -0.2)) : float(w.rng.Uniform(0.1, 0.7));
                w.personas[id].ties[other] = tie;
                Tie back = tie;
                back.affinity = std::clamp(tie.affinity + float(w.rng.Uniform(-0.2, 0.2)), -1.0f, 1.0f);
                w.personas[other].ties[id] = back;
            }
        }
    }

    // --- Economy: prices at base, stock at target, purifiers part-worn ---
    const double base[kGoods] = {t.price_base_food, t.price_base_water, t.price_base_meds, t.price_base_parts, t.price_base_chems};
    const double perCapita[kGoods] = {t.food_per_capita_day, t.water_per_capita_day, t.meds_per_capita_day, t.parts_per_capita_day, t.chems_per_capita_day};
    for (int d = 0; d < kDistricts; ++d) {
        DistrictState& ds = w.districts[d];
        const double pop = ds.backgroundPop + double(byDistrict[d].size());
        for (int g = 0; g < kGoods; ++g) {
            ds.basePrice[g] = base[g];
            ds.price[g] = base[g];
            ds.stock[g] = perCapita[g] * pop * t.stock_days_target;
        }
        ds.purifierCondition = w.rng.Uniform(0.35, 1.0);
    }

    WorldEvent e;
    e.kind = EventKind::Genesis;
    e.scale = Scale::World;
    Emit(w, e);
}

} // namespace detail
} // namespace morpheus
