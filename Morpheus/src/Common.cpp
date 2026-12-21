// Names, tuning I/O, and the helpers every engine shares.
#include "Systems.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace morpheus {

// ---------------------------------------------------------------------------------------------
// Tuning
// ---------------------------------------------------------------------------------------------

bool Tuning::Set(const std::string& key, double value) {
#define MORPHEUS_SET(type, name, def, doc)        \
    if (key == #name) {                           \
        name = static_cast<type>(value);          \
        return true;                              \
    }
    MORPHEUS_TUNING(MORPHEUS_SET)
#undef MORPHEUS_SET
    return false;
}

namespace {
void SkipWs(const std::string& s, size_t& i) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) ++i;
}
bool ReadString(const std::string& s, size_t& i, std::string& out) {
    if (i >= s.size() || s[i] != '"') return false;
    ++i;
    out.clear();
    while (i < s.size() && s[i] != '"') {
        if (s[i] == '\\' && i + 1 < s.size()) ++i;
        out += s[i++];
    }
    if (i >= s.size()) return false;
    ++i;
    return true;
}
} // namespace

bool Tuning::LoadJson(const std::string& text, std::string* error) {
    auto fail = [&](const std::string& why) {
        if (error) *error = why;
        return false;
    };
    size_t i = 0;
    SkipWs(text, i);
    if (i >= text.size() || text[i] != '{') return fail("expected '{'");
    ++i;
    for (;;) {
        SkipWs(text, i);
        if (i < text.size() && text[i] == '}') return true;
        std::string key;
        if (!ReadString(text, i, key)) return fail("expected a key string");
        SkipWs(text, i);
        if (i >= text.size() || text[i] != ':') return fail("expected ':' after " + key);
        ++i;
        SkipWs(text, i);
        if (i < text.size() && text[i] == '"') {
            // String values are only allowed for comment keys ("_doc", "_comment"...).
            std::string ignored;
            if (!ReadString(text, i, ignored)) return fail("bad string for " + key);
            if (key.empty() || key[0] != '_') return fail("non-numeric value for " + key);
        } else {
            const char* start = text.c_str() + i;
            char* end = nullptr;
            const double v = std::strtod(start, &end);
            if (end == start) return fail("expected a number for " + key);
            i += size_t(end - start);
            if (key.empty() || key[0] != '_') {
                if (!Set(key, v)) return fail("unknown tuning key " + key);
            }
        }
        SkipWs(text, i);
        if (i < text.size() && text[i] == ',') {
            ++i;
            continue;
        }
        SkipWs(text, i);
        if (i < text.size() && text[i] == '}') return true;
        return fail("expected ',' or '}'");
    }
}

std::string Tuning::ToJson() const {
    std::ostringstream o;
    o << "{\n";
    bool first = true;
#define MORPHEUS_JSON(type, name, def, doc)                \
    o << (first ? "" : ",\n") << "  \"" #name "\": " << name; \
    first = false;
    MORPHEUS_TUNING(MORPHEUS_JSON)
#undef MORPHEUS_JSON
    o << "\n}\n";
    return o.str();
}

double Tuning::StreetPayMin(int level) const {
    const double v[] = {street_pay_min_1, street_pay_min_2, street_pay_min_3, street_pay_min_4, street_pay_min_5};
    return v[std::clamp(level, 1, 5) - 1];
}
double Tuning::StreetPayMax(int level) const {
    const double v[] = {street_pay_max_1, street_pay_max_2, street_pay_max_3, street_pay_max_4, street_pay_max_5};
    return v[std::clamp(level, 1, 5) - 1];
}
double Tuning::OrgPayMin(int level) const {
    const double v[] = {org_pay_min_1, org_pay_min_2, org_pay_min_3, org_pay_min_4, org_pay_min_5};
    return v[std::clamp(level, 1, 5) - 1];
}
double Tuning::Lawless(int level) const {
    const double v[] = {lawless_1, lawless_2, lawless_3, lawless_4, lawless_5};
    return v[std::clamp(level, 1, 5) - 1];
}
double Tuning::OrgPayMax(int level) const {
    const double v[] = {org_pay_max_1, org_pay_max_2, org_pay_max_3, org_pay_max_4, org_pay_max_5};
    return v[std::clamp(level, 1, 5) - 1];
}

// ---------------------------------------------------------------------------------------------
// Names
// ---------------------------------------------------------------------------------------------

const char* ToString(District d) {
    static const char* n[] = {"Foundation", "The Undertrack", "Freightline Docks", "Halo Row", "Glasswater Exchange"};
    return int(d) < kDistricts ? n[int(d)] : "?";
}
const char* ToString(Good g) {
    static const char* n[] = {"food", "water", "medicine", "parts", "chems"};
    return int(g) < kGoods ? n[int(g)] : "?";
}
const char* ToString(Occupation o) {
    static const char* n[] = {"labourer", "grower", "water tech", "medic", "mechanic", "chemist",
                              "merchant", "fence",    "clerk",      "hunter", "enforcer"};
    return int(o) < int(Occupation::Count) ? n[int(o)] : "?";
}
const char* ToString(EventKind k) {
    static const char* n[] = {"Genesis", "PurifierFailed", "PurifierRepaired", "Shortage", "ShortageEnded",
                              "Hoarding", "Unrest", "DebtDefault", "Theft", "Assault", "Murder", "Sabotage",
                              "Migration", "FactionFormed", "FactionJoined", "FactionFractured",
                              "FactionCollapsed", "Leaderless", "SuccessionDispute", "LeaderChosen",
                              "TerritoryDispute", "Disappearance", "SwornVengeance", "BountyPosted",
                              "BountyTakenByRival", "BountyExpired", "BountyCompleted", "MarkEscaped",
                              "MarkReleased", "MarkFled", "CrowdIncident", "Promoted", "Faded"};
    static_assert(sizeof(n) / sizeof(n[0]) == size_t(EventKind::Count), "EventKind names out of date");
    return int(k) < int(EventKind::Count) ? n[int(k)] : "?";
}
const char* ToString(Scale s) {
    static const char* n[] = {"personal", "local", "district", "city", "world"};
    return n[int(s)];
}
const char* ToString(BountyType t) {
    static const char* n[] = {"street", "hidden warrant", "skip trace", "organisation", "succession", "saboteur"};
    return n[int(t)];
}
const char* ToString(BountyState s) {
    static const char* n[] = {"posted", "accepted", "completed", "failed", "expired", "taken by rival", "withdrawn"};
    return n[int(s)];
}
const char* ToString(Outcome o) {
    static const char* n[] = {"captured alive", "killed", "released for a bribe", "escaped"};
    return n[int(o)];
}
const char* ToString(LifeState s) {
    static const char* n[] = {"at large", "captured", "dead", "fled the city", "faded into the crowd"};
    return n[int(s)];
}
const char* ToString(Segment s) {
    static const char* n[] = {"", "north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest"};
    return n[int(s)];
}
const char* ToString(Band b) {
    static const char* n[] = {"lower", "mid", "upper"};
    return n[int(b)];
}
const char* ToString(Interaction i) {
    static const char* n[] = {"scanned", "questioned", "violence", "helped", "witnessed"};
    return n[int(i)];
}
const char* ToString(Invalid v) {
    static const char* n[] = {"ok", "mark missing", "mark not at large", "mark is protected canon",
                              "mark already has a contract", "no shape fragment (fairness rule)",
                              "too few decoys in the crowd", "requester cannot pay",
                              "requester is the mark's own faction", "zero pay"};
    return n[int(v)];
}

namespace {
// Fragment vocabulary. shortcut: content data in code; moves to DT_DescriptionFragments with the M1 schema.
const char* kCoatCut[] = {"long duster", "short jacket", "hooded parka", "work overalls", "high-collar coat", "cape coat"};
const char* kCoatColour[] = {"rust", "black", "grey", "oxblood", "teal", "ochre", "white"};
const char* kHeadgear[] = {"bare head", "wide-brim hat", "hood up", "respirator", "visor band", "flat cap", "shaved head"};
const char* kGait[] = {"steady walk", "limp", "quick stride", "shuffle", "swagger", "stoop"};
const char* kImplant[] = {"no visible implant", "jaw plate", "glowing eye", "neck port", "metal hand", "spine ridge"};
const char* kCompanion[] = {"alone", "with a dog", "with a minder", "with a child", "with a drone"};
} // namespace

std::string Describe(const Fragment& f) {
    switch (f.kind) {
    case FragmentKind::CoatCut: return kCoatCut[f.value % 6];
    case FragmentKind::CoatColour: return std::string(kCoatColour[f.value % 7]) + " coat";
    case FragmentKind::Headgear: return kHeadgear[f.value % 7];
    case FragmentKind::Gait: return kGait[f.value % 6];
    case FragmentKind::Implant: return kImplant[f.value % 6];
    case FragmentKind::Companion: return kCompanion[f.value % 5];
    }
    return "?";
}

namespace detail {

std::string RandomName(Rng& rng) {
    // Original syllables; no names from other works.
    static const std::vector<std::string> first = {
        "Ari", "Bex", "Cato", "Dara", "Eno", "Fen", "Gil", "Hale", "Ivo", "Jun", "Kesh", "Lio", "Mara",
        "Nell", "Oro", "Pell", "Quin", "Rhea", "Sev", "Tam", "Ulla", "Vos", "Wren", "Yara", "Zed",
        "Ilse", "Marek", "Odile", "Piet", "Saro", "Teza", "Volk", "Nadia", "Emre", "Lusa"};
    static const std::vector<std::string> pre = {"Ash", "Brin", "Cor", "Dun", "Esk", "Fal", "Gor", "Har",
                                                 "Ivel", "Kar", "Lom", "Mor", "Nar", "Ost", "Pry", "Rook",
                                                 "Sall", "Tor", "Vey", "Wick"};
    static const std::vector<std::string> suf = {"by", "den", "er", "ett", "ford", "holm", "ik", "ley",
                                                 "mar", "ne", "ow", "ric", "sen", "ton", "vale", "well"};
    return rng.Pick(first) + " " + rng.Pick(pre) + rng.Pick(suf);
}

const std::string& NameOf(const World& w, PersonaId id) {
    static const std::string ren = "Ren";
    static const std::string nobody = "someone";
    if (id == kRen) return ren;
    const Persona* p = w.P(id);
    return p ? p->name : nobody;
}

std::string FactionName(const World& w, FactionId id) {
    const Faction* f = w.F(id);
    return f ? f->name : std::string("no faction");
}

std::vector<PersonaId> Residents(const World& w, District d, PersonaId exclude) {
    std::vector<PersonaId> out;
    for (const Persona& p : w.personas)
        if (p.AtLarge() && p.district == d && p.id != exclude) out.push_back(p.id);
    return out;
}

std::vector<PersonaId> PickResidents(World& w, District d, int count, PersonaId exclude) {
    std::vector<PersonaId> pool = Residents(w, d, exclude);
    std::vector<PersonaId> out;
    while (count-- > 0 && !pool.empty()) {
        const uint32_t i = w.rng.Bounded(uint32_t(pool.size()));
        out.push_back(pool[i]);
        pool.erase(pool.begin() + i);
    }
    return out;
}

int MemberCount(const World& w, FactionId f) {
    int n = 0;
    for (const Persona& p : w.personas)
        if (p.AtLarge() && p.faction == f) ++n;
    return n;
}

std::vector<PersonaId> Members(const World& w, FactionId f) {
    std::vector<PersonaId> out;
    for (const Persona& p : w.personas)
        if (p.AtLarge() && p.faction == f) out.push_back(p.id);
    return out;
}

float& Relation(World& w, FactionId a, FactionId b) { return w.factions[a].relations[b]; }

District BelievedWhere(const Rumour& r, RumourId id, PersonaId believer, bool distorted) {
    // A distorted sighting points at another level instead.
    return distorted ? District((int(r.where) + 1 + (id + believer) % (kDistricts - 1)) % kDistricts) : r.where;
}

District Adjacent(World& w, District d) {
    const int i = int(d);
    if (i == 0) return District(1);
    if (i == kDistricts - 1) return District(kDistricts - 2);
    return District(w.rng.Chance(0.5) ? i - 1 : i + 1);
}

EventId Emit(World& w, WorldEvent e) {
    e.id = EventId(w.events.size());
    e.shift = w.shift;
    e.thread = (e.cause >= 0 && e.cause < e.id) ? w.events[e.cause].thread : e.id;
    if (e.text.empty()) e.text = Narrate(w, e);
    w.events.push_back(e);
    return e.id;
}

void Remember(World& w, Persona& p, MemoryKind kind, int32_t subject, float valence) {
    p.memories.push_back(Memory{w.shift, kind, subject, valence});
    const size_t cap = size_t(std::max(1, w.tuning.memory_cap));
    if (p.memories.size() > cap) p.memories.erase(p.memories.begin());
}

void Hear(World& w, Persona& listener, RumourId id, const Belief& belief) {
    if (belief.fidelity < w.tuning.rumour_min_fidelity) return;
    auto it = listener.beliefs.find(id);
    if (it != listener.beliefs.end()) {
        // Hearing it again from a better source sharpens it; a worse version is ignored.
        if (belief.fidelity > it->second.fidelity) it->second = belief;
        return;
    }
    listener.beliefs[id] = belief;
    const size_t cap = size_t(std::max(1, w.tuning.belief_cap));
    if (listener.beliefs.size() > cap) {
        auto weakest = listener.beliefs.begin();
        for (auto b = listener.beliefs.begin(); b != listener.beliefs.end(); ++b)
            if (b->second.fidelity * b->second.intensity < weakest->second.fidelity * weakest->second.intensity)
                weakest = b;
        listener.beliefs.erase(weakest);
    }
}

RumourId StartRumour(World& w, Rumour r, const std::vector<PersonaId>& hearers, float fidelity) {
    r.id = RumourId(w.rumours.size());
    r.shift = w.shift;
    w.rumours.push_back(r);
    for (PersonaId h : hearers)
        if (Persona* p = w.P(h)) Hear(w, *p, r.id, Belief{fidelity, 1.0f, false});
    return r.id;
}

void RemoveFromPlay(World& w, PersonaId id, LifeState state) {
    Persona* p = w.P(id);
    if (!p || !p->AtLarge()) return;
    p->life = state;
    p->notable = true;
    // Factions notice a missing leader in TickFactions (Leaderless -> succession).
}

std::vector<EventId> SpreadGrudge(World& w, PersonaId victim, int32_t culprit, float weight, EventId cause) {
    std::vector<EventId> out;
    Persona* v = w.P(victim);
    if (!v) return out;
    const bool dead = v->life == LifeState::Dead;
    for (auto& [otherId, tie] : v->ties) {
        Persona* o = w.P(otherId);
        if (!o || !o->AtLarge()) continue;
        // Ties are one-way records; use the other side's view of the victim when it exists.
        auto back = o->ties.find(victim);
        const float aff = back != o->ties.end() ? back->second.affinity : tie.affinity;
        if (aff < w.tuning.grudge_tie_threshold) continue;
        Remember(w, *o, dead ? MemoryKind::LostLovedOne : MemoryKind::LovedOneTaken, culprit, -aff);
        o->notable = true;
        if (culprit == kRen) {
            o->grudgeRen = std::min(1.0f, o->grudgeRen + aff * weight);
            // The named cast never turns on Ren by simulation; their arcs are authored.
            if (!o->swornAgainstRen && !o->protectedCanon && o->grudgeRen >= w.tuning.avenger_threshold &&
                o->traits.boldness > 0.55f && o->traits.temper > 0.5f) {
                o->swornAgainstRen = true;
                WorldEvent e;
                e.kind = EventKind::SwornVengeance;
                e.scale = Scale::Personal;
                e.district = o->district;
                e.a = o->id;
                e.b = victim;
                e.cause = cause;
                out.push_back(Emit(w, e));
            }
        } else if (Persona* c = w.P(culprit)) {
            Tie& t = o->ties[c->id];
            t.kind = TieKind::Rival;
            t.affinity = std::max(-1.0f, t.affinity - aff * weight);
        }
    }
    return out;
}

std::vector<Fragment> PickFragments(World& w, const Persona& mark) {
    // Two or three fragments; the first is always a shape fragment (GDD fairness rule).
    std::vector<Fragment> shape;
    shape.push_back({FragmentKind::CoatCut, mark.look.coatCut});
    shape.push_back({FragmentKind::Gait, mark.look.gait});
    if (mark.look.headgear) shape.push_back({FragmentKind::Headgear, mark.look.headgear});
    if (mark.look.implant) shape.push_back({FragmentKind::Implant, mark.look.implant});
    if (mark.look.companion) shape.push_back({FragmentKind::Companion, mark.look.companion});
    std::vector<Fragment> out;
    const uint32_t first = w.rng.Bounded(uint32_t(shape.size()));
    out.push_back(shape[first]);
    shape.erase(shape.begin() + first);
    out.push_back(Fragment{FragmentKind::CoatColour, mark.look.coatColour});
    if (w.rng.Chance(0.5) && !shape.empty()) out.push_back(shape[w.rng.Bounded(uint32_t(shape.size()))]);
    return out;
}

namespace {
uint8_t Value(const Appearance& a, FragmentKind k) {
    switch (k) {
    case FragmentKind::CoatCut: return a.coatCut;
    case FragmentKind::CoatColour: return a.coatColour;
    case FragmentKind::Headgear: return a.headgear;
    case FragmentKind::Gait: return a.gait;
    case FragmentKind::Implant: return a.implant;
    case FragmentKind::Companion: return a.companion;
    }
    return 0;
}
} // namespace

int CountDecoys(const World& w, const Persona& mark, const std::vector<Fragment>& fragments) {
    // A decoy matches part of the description (GDD AI: Decoy). Matching every fragment would make the
    // brief unsolvable, so decoys are people who match at least one fragment but not all of them.
    int n = 0;
    for (const Persona& p : w.personas) {
        if (!p.AtLarge() || p.id == mark.id || p.district != mark.district) continue;
        int matches = 0;
        for (const Fragment& f : fragments)
            if (Value(p.look, f.kind) == f.value) ++matches;
        if (matches > 0 && matches < int(fragments.size())) ++n;
    }
    return n;
}

// ---------------------------------------------------------------------------------------------
// Narration templates. These are the "simple text templates" stage: if the chronicle reads well
// with these, a local language model later only adds voice, never facts.
// ---------------------------------------------------------------------------------------------

std::string Narrate(const World& w, const WorldEvent& e) {
    const std::string a = NameOf(w, e.a);
    const std::string b = NameOf(w, e.b);
    const std::string f = FactionName(w, e.faction);
    const std::string f2 = FactionName(w, e.faction2);
    const std::string where = ToString(e.district);
    const std::string good = e.good >= 0 ? ToString(Good(e.good)) : "";
    char buf[512];
    switch (e.kind) {
    case EventKind::Genesis: return "The world begins.";
    case EventKind::PurifierFailed:
        if (e.a != kNone) return "The water purifier in " + where + " fails. Someone helped it along.";
        return "The water purifier in " + where + " breaks down.";
    case EventKind::PurifierRepaired: return "The water purifier in " + where + " runs again.";
    case EventKind::Shortage:
        std::snprintf(buf, sizeof buf, "%s runs short of %s; the price is up %.0f%%.", where.c_str(), good.c_str(),
                      (e.magnitude - 1.0) * 100.0);
        return buf;
    case EventKind::ShortageEnded: return "The " + good + " shortage in " + where + " eases.";
    case EventKind::Hoarding: return a + ", a merchant in " + where + ", pulls " + good + " off the market to sell later.";
    case EventKind::Unrest: return "Anger is rising in " + where + ".";
    case EventKind::DebtDefault:
        std::snprintf(buf, sizeof buf, "%s stops paying the Ledger, owing %.0f credits.", a.c_str(), e.magnitude);
        return buf;
    case EventKind::Theft:
        std::snprintf(buf, sizeof buf, "%s robs %s of %.0f credits in %s.", a.c_str(), b.c_str(), e.magnitude, where.c_str());
        return buf;
    case EventKind::Assault: return a + " beats " + b + " in " + where + ".";
    case EventKind::Murder: return a + " kills " + b + " in " + where + ".";
    case EventKind::Sabotage: return a + " of " + f + " sabotages the purifier in " + where + ".";
    case EventKind::Migration:
        std::snprintf(buf, sizeof buf, "%.0f people leave %s in a day.", e.magnitude, where.c_str());
        return buf;
    case EventKind::FactionFormed: return a + " founds " + f + " in " + where + ".";
    case EventKind::FactionJoined: return a + " joins " + f + ".";
    case EventKind::FactionFractured: return f2 + " splits from " + f + ", led by " + a + ".";
    case EventKind::FactionCollapsed: return f + " falls apart.";
    case EventKind::Leaderless: return f + " has lost its leader, " + a + ".";
    case EventKind::SuccessionDispute: return a + " and " + b + " both claim the leadership of " + f + ".";
    case EventKind::LeaderChosen: return a + " now leads " + f + ".";
    case EventKind::TerritoryDispute: return f + " and " + f2 + " are fighting over " + where + ".";
    case EventKind::Disappearance: return a + " has vanished from " + where + ".";
    case EventKind::SwornVengeance: return a + " swears to settle with Ren for what happened to " + b + ".";
    case EventKind::BountyPosted:
        std::snprintf(buf, sizeof buf, "The board posts a contract on %s in %s: %.0f credits.", a.c_str(), where.c_str(), e.magnitude);
        return buf;
    case EventKind::BountyTakenByRival: return a + " brings in " + b + " before anyone else can.";
    case EventKind::BountyExpired: return "The Ledger withdraws the contract on " + a + ".";
    case EventKind::BountyCompleted: return "Ren brings in " + a + (e.magnitude < 0 ? ", dead." : ".");
    case EventKind::MarkEscaped: return a + " escapes Ren and goes to ground.";
    case EventKind::MarkReleased: return "Ren takes " + a + "'s money and lets them walk.";
    case EventKind::MarkFled: return a + " slips out of " + where + ".";
    case EventKind::CrowdIncident: return "Ren deals with someone in the crowd in " + where + ".";
    case EventKind::Promoted: return a + " in " + where + " won't forget meeting Ren.";
    case EventKind::Faded: return a + " drifts back into the crowd in " + where + ".";
    case EventKind::Count: break;
    }
    return ToString(e.kind);
}

} // namespace detail
} // namespace morpheus
