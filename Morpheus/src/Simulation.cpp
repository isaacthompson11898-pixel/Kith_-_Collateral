// Orchestration and the player-facing API: board, resolution and its consequences, leads, reputation.
#include "Systems.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace morpheus {

using namespace detail;

Simulation::Simulation(uint64_t seed, const Tuning& tuning, const DirectorConfig& director) {
    world_.seed = seed;
    world_.rng.Seed(seed);
    world_.tuning = tuning;
    world_.director = director;
    Genesis(world_);
}

void Simulation::AdvanceShift() {
    World& w = world_;
    if (w.IsDayStart()) {
        TickEconomy(w);
        TickNeeds(w);
        TickFactions(w);
    }
    TickPersonas(w);
    TickBounties(w);
    ++w.shift;
}

void Simulation::AdvanceDays(int days) {
    const int shifts = days * std::max(1, world_.tuning.shifts_per_day);
    for (int i = 0; i < shifts; ++i) AdvanceShift();
}

std::vector<const Bounty*> Simulation::Board(int unlockedLevels) const {
    std::vector<const Bounty*> out;
    for (const Bounty& b : world_.bounties)
        if ((b.state == BountyState::Posted || b.state == BountyState::Accepted) && int(b.district) < unlockedLevels) out.push_back(&b);
    return out;
}

bool Simulation::Accept(BountyId id, std::string* error) {
    if (id < 0 || id >= BountyId(world_.bounties.size())) {
        if (error) *error = "no such contract";
        return false;
    }
    Bounty& b = world_.bounties[id];
    if (b.state != BountyState::Posted) {
        if (error) *error = std::string("contract is ") + ToString(b.state);
        return false;
    }
    b.state = BountyState::Accepted;
    world_.personas[b.mark].notable = true;
    return true;
}

Invalid Simulation::Validate(const Bounty& candidate) const { return ValidateBounty(world_, candidate); }

ResolveResult Simulation::Resolve(BountyId id, Outcome outcome, const ResolveContext& context) {
    World& w = world_;
    const Tuning& t = w.tuning;
    ResolveResult r;
    if (id < 0 || id >= BountyId(w.bounties.size())) {
        r.error = "no such contract";
        return r;
    }
    if (w.bounties[id].state != BountyState::Accepted) {
        r.error = "accept the contract first";
        return r;
    }
    Bounty& b = w.bounties[id];
    Persona& m = w.personas[b.mark];
    Faction& ledger = w.factions[w.ledger];
    const District where = m.district;
    r.ok = true;

    WorldEvent e;
    e.district = where;
    e.a = m.id;
    e.faction = b.requesterFaction;
    e.cause = b.origin;
    e.scale = Scale::Personal;

    Rumour rumour;
    rumour.subject = kRen;
    rumour.about = m.id;
    rumour.where = where;

    switch (outcome) {
    case Outcome::CapturedAlive:
    case Outcome::Killed: {
        const bool killed = outcome == Outcome::Killed;
        r.payout = killed ? (b.aliveOnly ? 0.0 : b.payDead) : b.payAlive;
        b.state = BountyState::Completed;
        RemoveFromPlay(w, m.id, killed ? LifeState::Dead : LifeState::Captured);
        r.ledgerStandingDelta = t.standing_capture;
        e.kind = EventKind::BountyCompleted;
        e.magnitude = killed ? -1.0 : 1.0;
        const EventId ev = Emit(w, e);
        r.events.push_back(ev);
        rumour.kind = killed ? RumourKind::RenKilled : RumourKind::RenBroughtIn;
        rumour.origin = ev;
        for (EventId g : SpreadGrudge(w, m.id, kRen, float(killed ? t.grudge_from_kill : t.grudge_from_capture), ev)) r.events.push_back(g);
        if (m.faction != kNone && m.faction != w.ledger) {
            r.factionStandingDelta = t.standing_faction_hit * (context.loud ? 1.5 : 1.0);
            Faction& mf = w.factions[m.faction];
            mf.standingRen = std::clamp(mf.standingRen + float(r.factionStandingDelta), float(-t.standing_cap), float(t.standing_cap));
        }
        if (Faction* req = w.F(b.requesterFaction); req && req->id != w.ledger) {
            req->wealth -= r.payout;
            req->standingRen = std::min(float(t.standing_cap), req->standingRen + 3.0f);
        }
        break;
    }
    case Outcome::ReleasedForBribe: {
        r.payout = std::min(b.bribe, m.credits);
        m.credits -= r.payout;
        b.state = BountyState::Failed;
        r.ledgerStandingDelta = t.standing_release;
        m.district = Adjacent(w, where);
        m.ties[kRen] = Tie{TieKind::Obligation, 0.4f};
        Remember(w, m, MemoryKind::WasReleasedByRen, kRen, 0.6f);
        e.kind = EventKind::MarkReleased;
        const EventId ev = Emit(w, e);
        r.events.push_back(ev);
        rumour.kind = RumourKind::RenReleased;
        rumour.origin = ev;
        break;
    }
    case Outcome::Escaped: {
        b.state = BountyState::Failed;
        r.escapeFee = std::round(b.payAlive * t.escape_fee_frac);
        // GDD Hunt, Failure: the file moves to a harder tier with a new look.
        ++m.wantedTier;
        m.look.coatColour = uint8_t((m.look.coatColour + 1 + w.rng.Range(0, 5)) % 7);
        m.look.headgear = uint8_t(w.rng.Range(0, 6));
        m.district = Adjacent(w, where);
        e.kind = EventKind::MarkEscaped;
        const EventId ev = Emit(w, e);
        r.events.push_back(ev);
        rumour.kind = RumourKind::RenReleased;  // the street hears "Ren let one get away"
        rumour.origin = ev;
        Candidate c;
        c.bounty = b;
        c.bounty.id = kNone;
        c.bounty.state = BountyState::Posted;
        c.bounty.origin = ev;
        c.bounty.district = m.district;
        c.bounty.fragments = PickFragments(w, m);
        c.bounty.payAlive = std::round(b.payAlive * (1.0 + t.escaped_tier_pay_mult) / 10.0) * 10.0;
        c.bounty.payDead = std::round(c.bounty.payAlive * t.dead_pay_frac / 10.0) * 10.0;
        c.severity = 0.8;
        c.expiresShift = w.shift + t.bounty_expiry_shifts * 2;
        w.directorState.pending.push_back(c);
        break;
    }
    }
    ledger.standingRen = std::clamp(ledger.standingRen + float(r.ledgerStandingDelta), float(-t.standing_cap), float(t.standing_cap));

    // The street talks. Witnesses at the scene, and everyone close to the mark.
    std::vector<PersonaId> hearers;
    if (context.witnessed) hearers = PickResidents(w, where, t.rumour_witnesses, m.id);
    const RumourId rid = StartRumour(w, rumour, hearers, 0.9f);
    for (const auto& [otherId, tie] : m.ties)
        if (Persona* o = w.P(otherId); o && o->AtLarge() && tie.affinity > 0.3f) Hear(w, *o, rid, Belief{1.0f, 1.2f, false});
    return r;
}

double Simulation::DeliverGoods(District d, Good g) {
    if (int(d) >= kDistricts || int(g) >= kGoods) return 0.0;
    return detail::DeliverGoods(world_, d, g);
}

double Simulation::FetchCost(Good g) const {
    if (int(g) >= kGoods) return 0.0;
    return detail::FetchCost(world_, g);
}

std::vector<Lead> Simulation::Leads(BountyId id) const {
    std::vector<Lead> out;
    if (id < 0 || id >= BountyId(world_.bounties.size())) return out;
    const Bounty& b = world_.bounties[id];
    for (const Persona& p : world_.personas) {
        if (!p.AtLarge() || p.id == b.mark) continue;
        for (const auto& [rid, belief] : p.beliefs) {
            const Rumour& r = world_.rumours[rid];
            if (r.kind != RumourKind::Sighting || r.subject != b.mark) continue;
            Lead l;
            l.witness = p.id;
            l.ageShifts = world_.shift - r.shift;
            l.fidelity = belief.fidelity;
            l.where = detail::BelievedWhere(r, rid, p.id, belief.distorted);
            l.wrong = l.where != world_.personas[b.mark].district;
            out.push_back(l);
        }
    }
    std::sort(out.begin(), out.end(), [](const Lead& a, const Lead& c) {
        const float sa = a.fidelity / (1.0f + a.ageShifts * 0.1f), sc = c.fidelity / (1.0f + c.ageShifts * 0.1f);
        return sa != sc ? sa > sc : a.witness < c.witness;
    });
    return out;
}

Opinion Simulation::OpinionOfRen(PersonaId id) const {
    Opinion o;
    const Persona* p = world_.P(id);
    if (!p) return o;
    for (const auto& [rid, belief] : p->beliefs) {
        const Rumour& r = world_.rumours[rid];
        if (r.subject != kRen) continue;
        ++o.rumoursHeard;
        const float s = belief.fidelity * belief.intensity;
        // A distorted capture is heard as a killing.
        const RumourKind k = (belief.distorted && r.kind == RumourKind::RenBroughtIn) ? RumourKind::RenKilled : r.kind;
        switch (k) {
        case RumourKind::RenKilled:
            o.fear += 0.35f * s;
            o.respect += (0.5f - p->traits.empathy) * 0.3f * s;
            break;
        case RumourKind::RenBroughtIn:
            o.respect += 0.25f * s;
            o.fear += 0.1f * s;
            break;
        case RumourKind::RenReleased:
            // Crooks like a hunter who can be bought; the honest do not.
            o.respect += (p->traits.greed - p->traits.loyalty) * 0.3f * s;
            break;
        default: break;
        }
    }
    o.grudge = p->grudgeRen;
    o.fear = std::clamp(o.fear, 0.0f, 1.0f);
    o.respect = std::clamp(o.respect, -1.0f, 1.0f);
    return o;
}

Opinion Simulation::DistrictOpinionOfRen(District d) const {
    Opinion sum;
    int n = 0;
    for (const Persona& p : world_.personas) {
        if (!p.AtLarge() || p.district != d) continue;
        const Opinion o = OpinionOfRen(p.id);
        sum.fear += o.fear;
        sum.respect += o.respect;
        sum.grudge += o.grudge;
        sum.rumoursHeard += o.rumoursHeard > 0 ? 1 : 0;  // how many have heard anything
        ++n;
    }
    if (n) {
        sum.fear /= float(n);
        sum.respect /= float(n);
        sum.grudge /= float(n);
    }
    return sum;
}

std::vector<Encounter> Simulation::Encounters() const {
    std::vector<Encounter> out;
    for (const WorldEvent& e : world_.events) {
        if (e.kind != EventKind::SwornVengeance) continue;
        const Persona* p = world_.P(e.a);
        if (!p || !p->AtLarge()) continue;
        out.push_back(Encounter{p->id, p->district, e.id, e.text});
    }
    return out;
}

PersonaId Simulation::FindByName(const std::string& name) const {
    for (const Persona& p : world_.personas)
        if (p.name == name) return p.id;
    return kNone;
}

std::vector<const WorldEvent*> Simulation::Thread(EventId thread) const {
    std::vector<const WorldEvent*> out;
    for (const WorldEvent& e : world_.events)
        if (e.thread == thread) out.push_back(&e);
    return out;
}

namespace {
struct Fnv {
    uint64_t h = 1469598103934665603ULL;
    void Bytes(const void* p, size_t n) {
        const unsigned char* c = static_cast<const unsigned char*>(p);
        for (size_t i = 0; i < n; ++i) { h ^= c[i]; h *= 1099511628211ULL; }
    }
    template <class T> void Pod(T v) { Bytes(&v, sizeof v); }
    // Doubles are hashed at fixed precision so a last-bit difference in a library call cannot hide a real fork.
    void Num(double v) { Pod(int64_t(std::llround(v * 100.0))); }
};
} // namespace

uint64_t Simulation::StateHash() const {
    const World& w = world_;
    Fnv f;
    f.Pod(int32_t(w.shift));
    f.Pod(w.rng.State());
    for (const DistrictState& d : w.districts) {
        for (double s : d.stock) f.Num(s);
        f.Num(d.purifierCondition);
        f.Pod(uint8_t(d.purifierOnline));
    }
    for (const Persona& p : w.personas) {
        f.Pod(uint8_t(p.life));
        f.Pod(uint8_t(p.district));
        f.Pod(int32_t(p.faction));
        f.Num(p.credits);
        f.Num(p.hunger);
        f.Pod(uint32_t(p.ties.size()));
        f.Pod(uint32_t(p.beliefs.size()));
    }
    for (const Faction& x : w.factions) {
        f.Pod(uint8_t(x.alive));
        f.Pod(int32_t(x.leader));
        f.Num(x.wealth);
        f.Num(x.cohesion);
    }
    f.Pod(uint64_t(w.events.size()));
    for (const Bounty& b : w.bounties) {
        f.Pod(uint8_t(b.state));
        f.Pod(int32_t(b.mark));
        f.Num(b.payAlive);
    }
    return f.h;
}

} // namespace morpheus
