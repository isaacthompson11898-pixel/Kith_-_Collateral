// World event engine -> quest generator -> narrative director -> board lifecycle.
// The generator turns what happened (thefts, defaults, sabotage, faction fights) into structured
// contract candidates. Validation rejects anything the game could not play. The director decides which
// valid candidates surface on Ren's board; the rest stay in the world, where rivals and time resolve them.
#include "Systems.h"

#include <algorithm>
#include <cmath>

namespace morpheus {
namespace detail {

namespace {

bool OrgScale(BountyType t) { return t == BountyType::Organisation || t == BountyType::Succession || t == BountyType::Saboteur; }

double PayFor(const World& w, BountyType type, District d, double severity, int tier) {
    const Tuning& t = w.tuning;
    const int level = int(d) + 1;
    severity = std::clamp(severity, 0.0, 1.0);
    double pay = 0.0;
    switch (type) {
    case BountyType::HiddenWarrant: pay = t.StreetPayMin(level) * t.hidden_warrant_pay_frac; break;
    case BountyType::Street:
    case BountyType::SkipTrace: pay = t.StreetPayMin(level) + (t.StreetPayMax(level) - t.StreetPayMin(level)) * severity; break;
    case BountyType::Organisation:
    case BountyType::Succession:
    case BountyType::Saboteur: pay = t.OrgPayMin(level) + (t.OrgPayMax(level) - t.OrgPayMin(level)) * severity; break;
    }
    pay *= 1.0 + tier * t.escaped_tier_pay_mult;
    return std::round(pay / 10.0) * 10.0;
}

bool MakeCandidate(World& w, BountyType type, PersonaId markId, FactionId requester, PersonaId requesterPersona,
                   double severity, bool violent, EventId origin, const std::string& offence, const std::string& effect) {
    Persona* m = w.P(markId);
    if (!m || !m->AtLarge() || m->protectedCanon) return false;
    Candidate c;
    c.severity = severity;
    c.violent = violent;
    c.expiresShift = w.shift + w.tuning.bounty_expiry_shifts;
    Bounty& b = c.bounty;
    b.type = type;
    b.mark = markId;
    b.requesterFaction = requester;
    b.requesterPersona = requesterPersona;
    b.district = m->district;
    b.origin = origin;
    b.thread = origin >= 0 ? w.events[origin].thread : kNone;
    b.fragments = PickFragments(w, *m);
    b.decoys = CountDecoys(w, *m, b.fragments);
    b.payAlive = PayFor(w, type, m->district, severity, m->wantedTier);
    b.payDead = std::round(b.payAlive * w.tuning.dead_pay_frac / 10.0) * 10.0;
    b.bribe = m->traits.greed > 0.4f ? std::floor(std::min(m->credits, b.payAlive * w.tuning.bribe_frac)) : 0.0;
    b.offence = offence;
    b.worldEffect = effect;
    const Invalid why = ValidateBounty(w, b);
    // A requester who cannot pay yet may raise the money (dues) before the candidate expires.
    if (why != Invalid::None && why != Invalid::RequesterCannotPay) {
        ++w.directorState.rejected[int(why)];
        return false;
    }
    m->notable = true;
    w.directorState.pending.push_back(c);
    return true;
}

PersonaId Lieutenant(const World& w, FactionId f) {
    PersonaId best = kNone;
    float score = -1.0f;
    for (const Persona& p : w.personas) {
        if (!p.AtLarge() || p.faction != f || p.protectedCanon) continue;
        const float s = p.traits.boldness + p.traits.temper * 0.5f + (p.id == w.factions[f].leader ? 0.3f : 0.0f);
        if (s > score) { score = s; best = p.id; }
    }
    return best;
}

PersonaId HoarderIn(const World& w, District d) {
    for (const Persona& p : w.personas)
        if (p.AtLarge() && p.district == d && p.hoard > 0) return p.id;
    return kNone;
}

void Generate(World& w) {
    const Tuning& t = w.tuning;
    for (; w.eventsScanned < w.events.size(); ++w.eventsScanned) {
        const WorldEvent e = w.events[w.eventsScanned];  // copy: generation can emit
        switch (e.kind) {
        case EventKind::Theft: {
            const bool small = e.magnitude < 50.0;
            MakeCandidate(w, small ? BountyType::HiddenWarrant : BountyType::Street, e.a, w.ledger, e.b,
                          std::clamp(e.magnitude / 150.0, 0.1, 0.6), false, e.id, "theft", "returns stolen credits");
            break;
        }
        case EventKind::Assault:
            MakeCandidate(w, BountyType::Street, e.a, w.ledger, e.b, 0.55, true, e.id, "assault", "the victim's family stops looking for revenge");
            break;
        case EventKind::Murder: {
            // A killing in a faction war: the victim's faction pays for the killer, who hides inside their own
            // organisation (GDD Organisation contracts: case it or crash it).
            const Faction* victimSide = w.F(e.faction2);
            const bool war = e.faction != kNone && victimSide && victimSide->alive && victimSide->id != w.ledger &&
                             victimSide->relations.count(e.faction) && victimSide->relations.at(e.faction) < -0.3f;
            if (war) MakeCandidate(w, BountyType::Organisation, e.a, e.faction2, kNone, 0.6, true, e.id, "murder in a faction war", "weakens " + FactionName(w, e.faction));
            else MakeCandidate(w, BountyType::Street, e.a, w.ledger, kNone, 0.95, true, e.id, "murder", "a killer off the street");
            break;
        }
        case EventKind::DebtDefault:
            MakeCandidate(w, BountyType::SkipTrace, e.a, w.ledger, kNone, std::clamp(e.magnitude / t.debt_max, 0.2, 0.9), false, e.id,
                          "defaulted on a Ledger debt", "the Ledger recovers the debt");
            break;
        case EventKind::Sabotage: {
            const Faction* holder = w.F(e.faction2);
            const FactionId req = holder && holder->wealth > t.OrgPayMin(int(e.district) + 1) ? e.faction2 : w.ledger;
            MakeCandidate(w, BountyType::Saboteur, e.a, req, kNone, 0.5, true, e.id, "sabotaged a water purifier", "proves who broke the purifier");
            break;
        }
        case EventKind::SuccessionDispute:
            MakeCandidate(w, BountyType::Succession, e.b, e.faction, e.a, 0.5, true, e.id,
                          "rival claimant to " + FactionName(w, e.faction), NameOf(w, e.a) + " takes the leadership");
            break;
        case EventKind::TerritoryDispute: {
            const Faction& fa = w.factions[e.faction];
            const Faction& fb = w.factions[e.faction2];
            const bool aPays = fa.wealth >= fb.wealth;
            const FactionId payer = aPays ? fa.id : fb.id;
            const FactionId target = aPays ? fb.id : fa.id;
            const PersonaId lt = Lieutenant(w, target);
            if (lt != kNone)
                MakeCandidate(w, BountyType::Organisation, lt, payer, kNone, 0.5, true, e.id,
                              "lieutenant of " + FactionName(w, target), FactionName(w, payer) + " gains ground in " + ToString(e.district));
            break;
        }
        case EventKind::FactionFormed:
        case EventKind::Hoarding: {
            // A group formed over thirst puts a price on the merchant hoarding the water.
            const PersonaId hoarder = e.kind == EventKind::Hoarding ? e.a : HoarderIn(w, e.district);
            if (hoarder == kNone) break;
            FactionId group = kNone;
            for (const Faction& f : w.factions)
                if (f.alive && !f.canonical && f.home == e.district &&
                    (f.cause == GrievanceCause::Hoarding || f.cause == GrievanceCause::Shortage)) group = f.id;
            if (group == kNone) break;
            bool already = false;
            for (const Candidate& c : w.directorState.pending)
                if (c.bounty.mark == hoarder) already = true;
            if (!already)
                MakeCandidate(w, BountyType::Street, hoarder, group, kNone, 0.4, false, e.id, "hoarding during a shortage",
                              "the hoard goes back on the market");
            break;
        }
        default: break;
        }
    }
}

double Weight(const DirectorConfig& c, const Candidate& k) {
    switch (k.bounty.type) {
    case BountyType::Street: return k.violent ? c.conflict * 0.6 + c.economy * 0.4 : c.economy * 0.7 + c.social * 0.3;
    case BountyType::HiddenWarrant: return c.economy * 0.6 + c.exploration * 0.4;
    case BountyType::SkipTrace: return c.economy * 0.8 + c.exploration * 0.2;
    case BountyType::Organisation: return c.conflict;
    case BountyType::Succession: return c.conflict * 0.5 + c.social * 0.5;
    case BountyType::Saboteur: return c.exploration * 0.6 + c.economy * 0.4;
    }
    return 0.5;
}

void Post(World& w, const Candidate& c) {
    Bounty b = c.bounty;
    b.id = BountyId(w.bounties.size());
    b.state = BountyState::Posted;
    b.postedShift = w.shift;
    b.expiresShift = w.shift + w.tuning.bounty_expiry_shifts;
    // Refresh against the crowd as it is now.
    const Persona& m = w.personas[b.mark];
    b.district = m.district;
    b.decoys = CountDecoys(w, m, b.fragments);
    w.bounties.push_back(b);
    WorldEvent e;
    e.kind = EventKind::BountyPosted;
    e.scale = OrgScale(b.type) ? Scale::District : Scale::Local;
    e.district = b.district;
    e.a = b.mark;
    e.faction = b.requesterFaction;
    e.magnitude = b.payAlive;
    e.cause = b.origin;
    Emit(w, e);
    // Someone always saw the mark recently: the first leads for the Locate phase.
    Rumour r;
    r.kind = RumourKind::Sighting;
    r.subject = b.mark;
    r.where = b.district;
    SettleWard(w, w.personas[b.mark]);
    r.ward = w.personas[b.mark].ward;
    r.origin = b.origin;
    StartRumour(w, r, PickResidents(w, b.district, 3, b.mark), 0.9f);
    ++w.directorState.threadOffers[b.thread];
}

void Direct(World& w) {
    const Tuning& t = w.tuning;
    DirectorState& ds = w.directorState;
    const DirectorConfig& cfg = w.director;
    ds.tension *= t.director_tension_decay;

    // Drop what can no longer happen.
    std::vector<Candidate> keep;
    for (const Candidate& c : ds.pending) {
        if (c.expiresShift < w.shift) continue;
        const Invalid why = ValidateBounty(w, c.bounty);
        if (why == Invalid::None || why == Invalid::RequesterCannotPay) keep.push_back(c);
    }
    ds.pending.swap(keep);

    std::array<int, kDistricts> street{}, org{};
    for (const Bounty& b : w.bounties) {
        if (b.state != BountyState::Posted && b.state != BountyState::Accepted) continue;
        (OrgScale(b.type) ? org : street)[int(b.district)]++;
    }

    // Score. Tension above the target dampens violence; below it, violence is welcome.
    const double targetTension = 0.5 + cfg.intensity * 3.0;
    std::vector<std::pair<double, size_t>> scored;
    for (size_t i = 0; i < ds.pending.size(); ++i) {
        const Candidate& c = ds.pending[i];
        if (ValidateBounty(w, c.bounty) != Invalid::None) continue;
        double s = Weight(cfg, c) * (0.6 + c.severity);
        if (ds.threadOffers.count(c.bounty.thread)) s *= 1.0 + t.director_thread_boost;
        if (c.violent) s *= ds.tension > targetTension ? 0.5 : 1.2;
        s += w.rng.Unit() * 0.15;
        scored.push_back({s, i});
    }
    std::sort(scored.begin(), scored.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });

    const int offers = std::max(1, int(std::lround(t.director_offers_per_shift * (0.5 + cfg.intensity))));
    std::vector<size_t> posted;
    for (const auto& [score, i] : scored) {
        if (int(posted.size()) >= offers) break;
        const Candidate& c = ds.pending[i];
        const int d = int(w.personas[c.bounty.mark].district);
        if (OrgScale(c.bounty.type) ? org[d] >= t.board_max_org : street[d] >= t.board_max_street) continue;
        (OrgScale(c.bounty.type) ? org : street)[d]++;
        Post(w, c);
        if (c.violent) ds.tension += 1.0;
        posted.push_back(i);
    }
    std::sort(posted.rbegin(), posted.rend());
    for (size_t i : posted) ds.pending.erase(ds.pending.begin() + long(i));
}

void Lifecycle(World& w) {
    const Tuning& t = w.tuning;
    for (size_t i = 0; i < w.bounties.size(); ++i) {
        if (w.bounties[i].state != BountyState::Posted) continue;  // accepted work is frozen: no clock on Ren
        Bounty& b = w.bounties[i];
        Persona& m = w.personas[b.mark];
        if (!m.AtLarge()) {
            b.state = BountyState::Withdrawn;
            continue;
        }
        if (w.shift >= b.expiresShift) {
            b.state = BountyState::Expired;
            WorldEvent e;
            e.kind = EventKind::BountyExpired;
            e.scale = Scale::Local;
            e.district = b.district;
            e.a = b.mark;
            e.cause = b.origin;
            Emit(w, e);
            continue;
        }
        // Rival hunters work the same board (GDD AI: Rival hunter). They only take what Ren has not accepted.
        std::vector<PersonaId> hunters;
        for (const Persona& p : w.personas)
            if (p.AtLarge() && p.job == Occupation::Hunter && p.district == m.district && p.id != m.id) hunters.push_back(p.id);
        if (!hunters.empty() && w.rng.Chance(t.rival_capture_chance * double(hunters.size()))) {
            const PersonaId hunter = w.rng.Pick(hunters);
            b.state = BountyState::TakenByRival;
            RemoveFromPlay(w, m.id, LifeState::Captured);
            w.personas[hunter].notable = true;
            WorldEvent e;
            e.kind = EventKind::BountyTakenByRival;
            e.scale = Scale::Local;
            e.district = b.district;
            e.a = hunter;
            e.b = m.id;
            e.cause = b.origin;
            const EventId ev = Emit(w, e);
            SpreadGrudge(w, m.id, hunter, float(t.grudge_from_capture), ev);
            continue;
        }
        // Marks move. The people who saw them go become leads.
        if (w.shift - b.lastMovedShift >= t.mark_flee_cooldown_shifts && w.rng.Chance(t.mark_flee_chance)) {
            b.lastMovedShift = w.shift;
            const District from = m.district;
            m.district = Adjacent(w, from);
            b.district = m.district;
            WorldEvent e;
            e.kind = EventKind::MarkFled;
            e.scale = Scale::Local;
            e.district = from;
            e.a = m.id;
            e.cause = b.origin;
            const EventId ev = Emit(w, e);
            Rumour r;
            r.kind = RumourKind::Sighting;
            r.subject = m.id;
            r.where = m.district;
            SettleWard(w, m);
            r.ward = m.ward;
            r.origin = ev;
            StartRumour(w, r, PickResidents(w, from, 4, m.id), 0.8f);
        }
    }
}

} // namespace

Invalid ValidateBounty(const World& w, const Bounty& b) {
    const Persona* m = w.P(b.mark);
    if (!m) return Invalid::MarkMissing;
    if (!m->AtLarge()) return Invalid::MarkNotAtLarge;
    if (m->protectedCanon) return Invalid::MarkProtected;
    for (const Bounty& o : w.bounties)
        if (o.id != b.id && o.mark == b.mark && (o.state == BountyState::Posted || o.state == BountyState::Accepted)) return Invalid::Duplicate;
    bool shape = false;
    for (const Fragment& f : b.fragments) shape |= f.IsShape();
    if (!shape) return Invalid::NoShapeFragment;
    if (CountDecoys(w, *m, b.fragments) < w.tuning.min_decoys) return Invalid::TooFewDecoys;
    if (b.payAlive <= 0.0) return Invalid::ZeroPay;
    if (b.requesterFaction != w.ledger) {
        const Faction* f = w.F(b.requesterFaction);
        if (b.type != BountyType::Succession && b.requesterFaction == m->faction && b.requesterFaction != kNone) return Invalid::RequesterIsMarksFaction;
        if (!f || !f->alive || f->wealth < b.payAlive) return Invalid::RequesterCannotPay;
    }
    return Invalid::None;
}

void TickBounties(World& w) {
    Generate(w);
    Direct(w);
    Lifecycle(w);
}

} // namespace detail
} // namespace morpheus
