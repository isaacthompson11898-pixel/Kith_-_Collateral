// Economic engine: production, consumption, purifiers, prices, trade. Then needs: wages, food, debt, grievance.
#include "Systems.h"

#include <algorithm>
#include <cmath>

namespace morpheus {
namespace detail {

namespace {

// shortcut: content data in code; moves to DT_DistrictProfiles when the UE layer lands.
// Share of each good a level's background population makes for itself (water comes from the purifier).
const double kSelfSufficiency[kDistricts][kGoods] = {
    {0.84, 0.0, 0.85, 1.05, 1.30}, // Foundation: cheap chems, short of food
    {0.86, 0.0, 0.88, 1.15, 1.10}, // The Undertrack: parts from the transit yards
    {1.15, 0.0, 0.92, 1.05, 0.80}, // Freightline Docks: food comes in through the docks
    {0.95, 0.0, 1.05, 0.90, 0.80}, // Halo Row
    {0.90, 0.0, 1.10, 0.85, 0.75}, // Glasswater Exchange
};

// Which good a simulated worker adds to, and their pay relative to a labourer.
int Produces(Occupation o) {
    switch (o) {
    case Occupation::Grower: return int(Good::Food);
    case Occupation::WaterTech: return int(Good::Water);
    case Occupation::Medic: return int(Good::Meds);
    case Occupation::Mechanic: return int(Good::Parts);
    case Occupation::Chemist: return int(Good::Chems);
    default: return -1;
    }
}
double WageMult(Occupation o) {
    // shortcut: content data in code; moves to DT_Occupations.
    static const double m[] = {1.0, 1.0, 1.3, 2.0, 1.4, 1.6, 0.6, 1.2, 1.5, 1.8, 1.6};
    return m[int(o)];
}

double PerCapita(const Tuning& t, int g) {
    const double v[kGoods] = {t.food_per_capita_day, t.water_per_capita_day, t.meds_per_capita_day,
                              t.parts_per_capita_day, t.chems_per_capita_day};
    return v[g];
}

double Population(const World& w, int d) {
    int n = 0;
    for (const Persona& p : w.personas)
        if (p.AtLarge() && int(p.district) == d) ++n;
    return w.districts[d].backgroundPop + n;
}

double TargetStock(const World& w, int d, int g) { return PerCapita(w.tuning, g) * Population(w, d) * w.tuning.stock_days_target; }

void Reprice(World& w, int d) {
    DistrictState& ds = w.districts[d];
    const Tuning& t = w.tuning;
    for (int g = 0; g < kGoods; ++g) {
        const double target = TargetStock(w, d, g);
        const double ratio = target / std::max(1.0, ds.stock[g]);
        const double mult = std::clamp(std::pow(ratio, t.price_elasticity), t.price_min_mult, t.price_max_mult);
        ds.price[g] = ds.basePrice[g] * mult;
    }
}

void TickPurifier(World& w, int d) {
    DistrictState& ds = w.districts[d];
    const Tuning& t = w.tuning;
    if (ds.purifierOnline) {
        ds.purifierCondition = std::max(0.0, ds.purifierCondition - t.facility_decay_per_day);
        const double failChance = t.facility_fail_chance_at_zero * (1.0 - ds.purifierCondition) * (1.0 - ds.purifierCondition);
        if (w.rng.Chance(failChance)) {
            ds.purifierOnline = false;
            ds.purifierSaboteur = kNone;
            WorldEvent e;
            e.kind = EventKind::PurifierFailed;
            e.scale = Scale::District;
            e.district = District(d);
            ds.purifierFailureEvent = Emit(w, e);
        }
        return;
    }
    // Offline: the level's mechanics repair it. If Ren has taken the mechanics, it stays down longer.
    int mechanics = 0;
    for (const Persona& p : w.personas)
        if (p.AtLarge() && int(p.district) == d && p.job == Occupation::Mechanic) ++mechanics;
    ds.purifierCondition = std::min(1.0, ds.purifierCondition + t.facility_repair_per_mechanic_day * mechanics);
    if (ds.purifierCondition >= 1.0) {
        ds.purifierOnline = true;
        WorldEvent e;
        e.kind = EventKind::PurifierRepaired;
        e.scale = Scale::District;
        e.district = District(d);
        e.cause = ds.purifierFailureEvent;
        Emit(w, e);
        ds.purifierFailureEvent = kNone;
        ds.purifierSaboteur = kNone;
    }
}

void DetectShortage(World& w, int d) {
    DistrictState& ds = w.districts[d];
    for (int g = 0; g < kGoods; ++g) {
        const double target = TargetStock(w, d, g);
        if (!ds.shortage[g] && ds.stock[g] < target * 0.25) {
            ds.shortage[g] = true;
            WorldEvent e;
            e.kind = EventKind::Shortage;
            e.scale = g <= int(Good::Meds) ? Scale::District : Scale::Local;
            e.district = District(d);
            e.good = g;
            e.magnitude = ds.price[g] / ds.basePrice[g];
            if (g == int(Good::Water) && !ds.purifierOnline) e.cause = ds.purifierFailureEvent;
            ds.shortageEvent[g] = Emit(w, e);
        } else if (ds.shortage[g] && ds.stock[g] > target * 0.6) {
            ds.shortage[g] = false;
            WorldEvent e;
            e.kind = EventKind::ShortageEnded;
            e.scale = g <= int(Good::Meds) ? Scale::District : Scale::Local;
            e.district = District(d);
            e.good = g;
            e.cause = ds.shortageEvent[g];
            Emit(w, e);
            ds.shortageEvent[g] = kNone;
            // Hoarders release their stock once prices fall.
            for (Persona& p : w.personas) {
                if (p.hoardGood == g && int(p.district) == d && p.hoard > 0) {
                    ds.stock[g] += p.hoard;
                    p.credits += p.hoard * ds.price[g] * 0.5;
                    p.hoard = 0;
                    p.hoardGood = -1;
                }
            }
        }
    }
}

void Trade(World& w) {
    const Tuning& t = w.tuning;
    // Background trade between neighbouring levels: goods drift towards the dearer level.
    for (int d = 0; d + 1 < kDistricts; ++d) {
        for (int g = 0; g < kGoods; ++g) {
            DistrictState& lo = w.districts[d];
            DistrictState& hi = w.districts[d + 1];
            DistrictState* cheap = lo.price[g] < hi.price[g] ? &lo : &hi;
            DistrictState* dear = cheap == &lo ? &hi : &lo;
            if (dear->price[g] < cheap->price[g] * (1.0 + t.trade_min_margin)) continue;
            const double moved = cheap->stock[g] * t.background_trade_rate;
            cheap->stock[g] -= moved;
            dear->stock[g] += moved;
        }
    }
    // Simulated merchants: move a load to a dearer neighbour, or hoard in a shortage if greedy.
    for (Persona& p : w.personas) {
        if (!p.AtLarge() || p.job != Occupation::Merchant) continue;
        DistrictState& home = w.D(p.district);
        int shortGood = -1;
        for (int g = 0; g < 2; ++g)  // people hoard what others cannot live without: food and water
            if (home.shortage[g]) shortGood = g;
        if (shortGood >= 0 && p.hoard <= 0 && p.traits.greed > t.hoard_greed_threshold && w.rng.Chance(0.3)) {
            const double take = std::min(home.stock[shortGood] * 0.1, t.trade_volume * PerCapita(t, shortGood) * 3.0);
            home.stock[shortGood] -= take;
            p.hoard = take;
            p.hoardGood = shortGood;
            p.notable = true;
            WorldEvent e;
            e.kind = EventKind::Hoarding;
            e.scale = Scale::Local;
            e.district = p.district;
            e.a = p.id;
            e.good = shortGood;
            e.cause = home.shortageEvent[shortGood];
            const EventId ev = Emit(w, e);
            Rumour r;
            r.kind = RumourKind::Hoarding;
            r.subject = p.id;
            r.where = p.district;
            r.origin = ev;
            StartRumour(w, r, PickResidents(w, p.district, 5, p.id), 0.9f);
            continue;
        }
        const District other = Adjacent(w, p.district);
        DistrictState& there = w.D(other);
        int best = -1;
        double bestGap = 1.0 + t.trade_min_margin;
        for (int g = 0; g < kGoods; ++g) {
            const double gap = there.price[g] / std::max(0.01, home.price[g]);
            if (gap > bestGap && home.stock[g] > 3.0 * t.trade_volume * PerCapita(t, g)) { bestGap = gap; best = g; }
        }
        if (best < 0) continue;
        const double load = t.trade_volume * PerCapita(t, best);
        home.stock[best] -= load;
        there.stock[best] += load;
        p.credits += load * home.price[best] * (bestGap - 1.0) * 0.1;
    }
}

} // namespace

void TickEconomy(World& w) {
    const Tuning& t = w.tuning;
    for (int d = 0; d < kDistricts; ++d) {
        DistrictState& ds = w.districts[d];
        TickPurifier(w, d);
        const double pop = Population(w, d);
        for (int g = 0; g < kGoods; ++g) {
            // Dear goods draw supply (and imports through the docks and skyport); cheap goods lose it.
            // That keeps prices near base in normal times, so only real shocks (a purifier, a war) cause shortages.
            const double priceRatio = ds.price[g] / std::max(0.01, ds.basePrice[g]);
            double people;
            if (g == int(Good::Water)) {
                const double trucked = ds.backgroundPop * t.water_import_max * std::clamp((priceRatio - 1.0) / 4.0, 0.0, 1.0);
                people = (ds.purifierOnline ? t.facility_water_people : 0.0) + trucked;
            } else {
                const double response = std::clamp(std::pow(priceRatio, t.supply_elasticity), t.supply_min_mult, t.supply_max_mult);
                people = ds.backgroundPop * kSelfSufficiency[d][g] * response;
            }
            ds.stock[g] += PerCapita(t, g) * people;
            ds.stock[g] = std::max(0.0, ds.stock[g] - PerCapita(t, g) * pop);
        }
    }
    // Simulated producers: each stands for a work crew, so taking one out of play is felt.
    for (const Persona& p : w.personas) {
        const int g = Produces(p.job);
        if (p.AtLarge() && g >= 0) w.D(p.district).stock[g] += t.worker_output_mult * PerCapita(t, g);
    }
    for (int d = 0; d < kDistricts; ++d)
        for (int g = 0; g < kGoods; ++g)
            w.districts[d].stock[g] = std::min(w.districts[d].stock[g], PerCapita(t, g) * Population(w, d) * t.stock_cap_days);
    for (int d = 0; d < kDistricts; ++d) Reprice(w, d);
    Trade(w);
    for (int d = 0; d < kDistricts; ++d) {
        Reprice(w, d);
        DetectShortage(w, d);
    }
}

void TickNeeds(World& w) {
    const Tuning& t = w.tuning;
    std::array<double, kDistricts> grievanceSum{};
    std::array<int, kDistricts> residents{};
    for (Persona& p : w.personas) {
        if (!p.AtLarge()) continue;
        DistrictState& ds = w.D(p.district);
        const int d = int(p.district);

        // Wages. Hunters, Enforcers and fences are paid by their organisations; merchants mostly by trade.
        p.credits += t.wage_base * std::pow(t.wage_level_mult, d) * WageMult(p.job) * (0.8 + 0.4 * p.traits.greed);

        p.credits -= std::min(p.credits, t.living_cost * std::pow(t.wage_level_mult, d));

        // Eat and drink, at today's price.
        const double meal = ds.price[int(Good::Food)] * t.food_per_capita_day + ds.price[int(Good::Water)] * t.water_per_capita_day;
        const bool waterShort = ds.shortage[int(Good::Water)] && ds.stock[int(Good::Water)] < 1.0;
        if (p.credits >= meal && !waterShort) {
            p.credits -= meal;
            p.hunger = std::max(0.0f, p.hunger - float(t.hunger_fall_fed));
        } else {
            p.hunger = std::min(1.0f, p.hunger + float(t.hunger_rise_unfed));
        }

        // The Ledger's daily cut.
        if (p.debt > 0) {
            const double due = std::max(1.0, p.debt * t.debt_payment_frac);
            if (p.credits >= due) {
                p.credits -= due;
                p.debt = std::max(0.0, p.debt - due);
                p.missedPayments = 0;
            } else if (++p.missedPayments > t.default_grace_days) {
                p.missedPayments = 0;
                p.notable = true;
                p.cause = GrievanceCause::Debt;
                p.grievance = std::min(1.0f, p.grievance + 0.2f);
                WorldEvent e;
                e.kind = EventKind::DebtDefault;
                e.scale = Scale::Personal;
                e.district = p.district;
                e.a = p.id;
                e.faction = w.ledger;
                e.magnitude = p.debt;
                Emit(w, e);
            }
        }

        // Grievance: shortages, hoarders people have heard about, and slow decay.
        int shortGood = -1;
        for (int g = 0; g < 2; ++g)  // food and water are what people riot over
            if (ds.shortage[g]) shortGood = g;
        bool heardHoarder = false;
        for (const auto& [rid, belief] : p.beliefs)
            if (w.rumours[rid].kind == RumourKind::Hoarding && w.rumours[rid].where == p.district) heardHoarder = true;
        if (heardHoarder && ds.shortage[int(Good::Water)] + ds.shortage[int(Good::Food)] > 0) {
            p.grievance = std::min(1.0f, p.grievance + float(t.grievance_from_shortage) * 1.5f);
            p.cause = GrievanceCause::Hoarding;
            p.causeDetail = d;
        } else if (shortGood >= 0) {
            p.grievance = std::min(1.0f, p.grievance + float(t.grievance_from_shortage) * (1.0f + p.hunger));
            if (p.cause != GrievanceCause::Debt || p.grievance < 0.3f) {
                p.cause = GrievanceCause::Shortage;
                p.causeDetail = shortGood;
            }
        } else {
            p.grievance = std::max(0.0f, p.grievance - float(t.grievance_decay));
            if (p.grievance <= 0.0f) p.cause = GrievanceCause::None;
        }
        grievanceSum[d] += p.grievance;
        ++residents[d];
    }

    // Unrest per level: crossing one half is a district-scale event.
    for (int d = 0; d < kDistricts; ++d) {
        DistrictState& ds = w.districts[d];
        const double before = ds.unrest;
        ds.unrest = residents[d] ? grievanceSum[d] / residents[d] : 0.0;
        if (before < 0.4 && ds.unrest >= 0.4) {
            WorldEvent e;
            e.kind = EventKind::Unrest;
            e.scale = Scale::District;
            e.district = District(d);
            e.magnitude = ds.unrest;
            for (int g = 0; g < kGoods; ++g)
                if (ds.shortageEvent[g] != kNone) e.cause = ds.shortageEvent[g];
            Emit(w, e);
        }
    }
}

double DeliverGoods(World& w, District d, Good g) {
    // A fetch branch: Ren brings a load of the good to the level. Same units as a merchant's trade.
    const double load = w.tuning.fetch_volume * PerCapita(w.tuning, int(g));
    w.districts[int(d)].stock[int(g)] += load;
    return load;
}

double FetchCost(const World& w, Good g) {
    // Ren buys the load where it is cheapest; the game takes it from Ren's credits.
    double cheapest = w.districts[0].price[int(g)];
    for (const DistrictState& ds : w.districts) cheapest = std::min(cheapest, ds.price[int(g)]);
    return w.tuning.fetch_volume * PerCapita(w.tuning, int(g)) * cheapest;
}

} // namespace detail
} // namespace morpheus
