// Morpheus Voice: persona cards, bark slots, prompts and line checks. See VOICE.md.
// Unity-build safe: internal helpers live in voice_detail and use names no other file uses.
#include "morpheus/Voice.h"

#include "Systems.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace morpheus {
namespace voice_detail {

const char* const kRenFull = "Ren Vale";

struct VoiceHash {
    uint64_t h = 1469598103934665603ull;
    void Add(const std::string& s) {
        for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; }
        h ^= 0xff; h *= 1099511628211ull;  // separator, so "ab"+"c" != "a"+"bc"
    }
    void Add(int64_t v) { Add(std::to_string(v)); }
};

std::string Lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

/** Curly apostrophes and quotes to plain ASCII, so the checks see one spelling. */
std::string Plain(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = s[i];
        if (c == 0xE2 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0x80) {
            const unsigned char d = s[i + 2];
            if (d == 0x98 || d == 0x99) { out += '\''; i += 2; continue; }
            if (d == 0x9C || d == 0x9D) { out += '"'; i += 2; continue; }
            if (d == 0x93 || d == 0x94) { out += '-'; i += 2; continue; }
        }
        out += char(c);
    }
    return out;
}

void AddName(PersonaCard& c, const std::string& n) {
    if (n.empty() || n == "?") return;
    if (std::find(c.allowedNames.begin(), c.allowedNames.end(), n) == c.allowedNames.end()) c.allowedNames.push_back(n);
}

const Bounty* OpenBountyOn(const World& w, PersonaId id) {
    const Bounty* best = nullptr;
    for (const Bounty& b : w.bounties) {
        if (b.mark != id) continue;
        if (b.state == BountyState::Accepted) return &b;
        if (b.state == BountyState::Posted && !best) best = &b;
    }
    return best;
}

bool IsActiveMark(const World& w, PersonaId id) { return OpenBountyOn(w, id) != nullptr; }

const char* TieWord(TieKind k) {
    switch (k) {
    case TieKind::Family: return "family";
    case TieKind::Friend: return "friend";
    case TieKind::Colleague: return "workmate";
    case TieKind::Rival: return "rival";
    case TieKind::Creditor: return "creditor";
    case TieKind::Debtor: return "debtor";
    case TieKind::Obligation: return "someone you owe";
    default: return "acquaintance";
    }
}

std::string WhoName(const World& w, int32_t who) {
    if (who == kRen) return kRenFull;
    const Persona* p = w.P(who);
    return p ? p->name : std::string();
}

std::string Surname(const std::string& full) {
    const size_t sp = full.rfind(' ');
    return sp == std::string::npos ? full : full.substr(sp + 1);
}

/** Which facts each slot may draw on (VOICE.md 3): a stranger-hunter bark never hears Ren's name,
 *  a witness talks about the sighting and nothing else. */
bool SlotUses(VoiceSlot slot, BeliefKind k) {
    switch (slot) {
    case VoiceSlot::Idle: return true;
    case VoiceSlot::SpotsRen: return k == BeliefKind::Contract || k == BeliefKind::Level || k == BeliefKind::Tie;
    case VoiceSlot::RecognisesRen: return k == BeliefKind::AboutRen || k == BeliefKind::Memory || k == BeliefKind::Contract;
    case VoiceSlot::Flees:
    case VoiceSlot::Cornered:
    case VoiceSlot::Bargaining: return k == BeliefKind::Contract || k == BeliefKind::AboutRen || k == BeliefKind::Tie;
    case VoiceSlot::Ambush: return k == BeliefKind::AboutRen || k == BeliefKind::Memory;
    case VoiceSlot::Witness: return k == BeliefKind::Sighting;
    default: return false;
    }
}

} // namespace voice_detail

using namespace voice_detail;

const HeroCard& RenCard() {
    static const HeroCard ren = [] {
        HeroCard h;
        h.role = "a bounty hunter who works contracts for the Ledger";
        h.publicFacts = {
            "Ren Vale is a bounty hunter. He takes contracts from the Ledger's board.",
            "He is climbing Mirethe level by level.",
        };
        // From knowledge/L0.md. Never sent with a crowd persona's prompt.
        h.privateFacts = {
            "He was raised a thief in the Quiet Hand.",
            "His father Teodor sold him to the Ledger to clear Teodor's own life debt.",
            "He is working off a bond to win a ship and leave Mirethe after his father.",
        };
        return h;
    }();
    return ren;
}

std::string PronounsFor(const std::string& name) {
    uint64_t h = 1469598103934665603ull;
    for (unsigned char c : name) { h ^= c; h *= 1099511628211ull; }
    const int r = int(h % 20);
    return r < 9 ? "he/him" : r < 18 ? "she/her" : "they/them";
}

const SlotSpec& Spec(VoiceSlot s) {
    static const SlotSpec specs[] = {
        {VoiceSlot::Idle, "idle", "Muttered to yourself or a neighbour while going about your day. Ren is not involved.", 2, 14, ""},
        {VoiceSlot::SpotsRen, "spots_ren", "A hunter you do not know by name walks past you.", 2, 12, ""},
        {VoiceSlot::RecognisesRen, "recognises_ren", "You recognise Ren Vale walking towards you.", 2, 14, ""},
        {VoiceSlot::Flees, "flees", "You realise the hunter is after you and you run.", 2, 10, ""},
        {VoiceSlot::Cornered, "cornered", "Ren Vale has you cornered with no way out.", 2, 14, ""},
        {VoiceSlot::Bargaining, "bargaining", "Cornered, you offer Ren Vale money to let you go. Say the amount only as {bribe}.", 2, 16, "{bribe}"},
        {VoiceSlot::Ambush, "ambush", "You have found Ren Vale and you mean to make them pay for what they did.", 2, 14, ""},
        {VoiceSlot::Witness, "witness", "Ren Vale asks if you have seen the person they are hunting. Say what you believe, even if unsure.", 2, 20, ""},
    };
    return specs[std::min(int(s), int(VoiceSlot::Count) - 1)];
}

const char* ToString(VoiceSlot s) { return Spec(s).name; }

const char* ToString(LineReject r) {
    static const char* n[] = {"ok", "empty", "too_long", "has_digits", "unknown_name", "leak", "bad_placeholder", "meta", "wrong_script", "contradiction"};
    return n[int(r)];
}

PersonaCard BuildCard(const Simulation& sim, PersonaId id) {
    const World& w = sim.GetWorld();
    PersonaCard c;
    const Persona* p = w.P(id);
    if (!p) return c;
    c.id = id;
    c.name = p->name;
    c.pronouns = PronounsFor(p->name);
    c.age = p->age;
    c.job = ToString(p->job);
    c.level = ToString(p->district);
    AddName(c, p->name);
    AddName(c, "Ren");
    AddName(c, kRenFull);
    AddName(c, "Mirethe");
    for (int d = 0; d < kDistricts; ++d) AddName(c, ToString(District(d)));  // the levels are common knowledge
    for (const Faction& f : w.factions)
        if (f.canonical && f.alive) AddName(c, f.name);  // so are the big organisations

    if (const Faction* f = w.F(p->faction)) {
        c.faction = f->name;
        c.factionRole = f->leader == id ? "leader" : "member";
        AddName(c, f->name);
    }

    const Traits& t = p->traits;
    auto trait = [&](float v, const char* hi, const char* lo) {
        if (v > 0.65f) c.temperament.push_back(hi);
        else if (v < 0.35f && lo) c.temperament.push_back(lo);
    };
    trait(t.boldness, "bold", "timid");
    trait(t.greed, "greedy", nullptr);
    trait(t.loyalty, "loyal", "fickle");
    trait(t.empathy, "kind", "cold");
    trait(t.temper, "short-tempered", "calm");
    trait(t.sociability, "talkative", "quiet");
    if (c.temperament.empty()) c.temperament.push_back("steady");

    if (p->hunger > 0.6f) c.mood = "hungry and desperate";
    else if (p->grievance > 0.55f) {
        switch (p->cause) {
        case GrievanceCause::Shortage: c.mood = std::string("angry about the ") + ToString(Good(p->causeDetail)) + " shortage"; break;
        case GrievanceCause::Debt: c.mood = "angry about debts to the Ledger"; break;
        case GrievanceCause::Faction: c.mood = "angry at " + detail::FactionName(w, p->causeDetail); AddName(c, detail::FactionName(w, p->causeDetail)); break;
        case GrievanceCause::Hoarding: c.mood = "angry at the hoarders"; break;
        default: c.mood = "bitter"; break;
        }
    } else if (p->hunger > 0.3f) c.mood = "tired and underfed";
    else c.mood = "getting by";

    const Opinion o = sim.OpinionOfRen(id);
    if (p->swornAgainstRen) c.viewOfRen = "has sworn to make Ren Vale pay";
    else if (o.grudge > 0.4f) c.viewOfRen = "holds a grudge against Ren Vale";
    else if (o.rumoursHeard == 0) c.viewOfRen = "has never heard of Ren Vale";
    else if (o.fear > 0.4f) c.viewOfRen = "is afraid of Ren Vale";
    else if (o.respect > 0.3f) c.viewOfRen = "respects Ren Vale";
    else if (o.respect < -0.2f) c.viewOfRen = "looks down on Ren Vale";
    else c.viewOfRen = "has heard of Ren Vale but has no strong feeling";

    // What this persona believes, most important first.
    if (const Bounty* b = OpenBountyOn(w, id)) {
        c.Tell(BeliefKind::Contract, "There is a contract out on you" + (b->offence.empty() ? std::string(".") : " for " + b->offence + "."));
        c.bribe = b->bribe;
    }
    for (const auto& [rid, belief] : p->beliefs) {
        const Rumour& r = w.rumours[rid];
        if (r.kind == RumourKind::Sighting && r.subject != id && IsActiveMark(w, r.subject)) {
            const District believed = detail::BelievedWhere(r, rid, id, belief.distorted);
            const Persona* mark = w.P(r.subject);
            c.Tell(BeliefKind::Sighting, "You think you saw " + mark->name + " around " + ToString(believed) +
                                 (belief.fidelity < 0.5f ? ", but you are not sure." : "."));
            AddName(c, mark->name);
            if (c.witnessOf.empty() || (OpenBountyOn(w, r.subject)->state == BountyState::Accepted)) {
                c.witnessOf = mark->name;
                c.witnessWhere = ToString(believed);
                c.witnessOfPronouns = PronounsFor(mark->name);
            }
            if (believed != mark->district && mark->district != p->district)
                c.doesNotKnow.push_back(ToString(mark->district));
        }
    }
    int renTold = 0;  // the three most recent things heard about Ren
    for (auto bit = p->beliefs.rbegin(); bit != p->beliefs.rend() && renTold < 3; ++bit) {
        const RumourId rid = bit->first;
        const Belief& belief = bit->second;
        const Rumour& r = w.rumours[rid];
        if (r.subject != kRen) continue;
        const std::string who = WhoName(w, r.about);
        if (who.empty()) continue;
        RumourKind k = r.kind;
        if (belief.distorted && k == RumourKind::RenBroughtIn) k = RumourKind::RenKilled;
        if (k == RumourKind::RenKilled) c.Tell(BeliefKind::AboutRen, "You heard Ren Vale killed " + who + ".");
        else if (k == RumourKind::RenBroughtIn) c.Tell(BeliefKind::AboutRen, "You heard Ren Vale brought in " + who + " alive.");
        else if (k == RumourKind::RenReleased) c.Tell(BeliefKind::AboutRen, "You heard Ren Vale let " + who + " go for a bribe.");
        else continue;
        if (std::find(c.believes.begin(), c.believes.end() - 1, c.believes.back()) != c.believes.end() - 1) {
            c.believes.pop_back();
            c.beliefKinds.pop_back();  // the same story heard twice
            continue;
        }
        AddName(c, who);
        ++renTold;
    }
    for (const auto& [rid, belief] : p->beliefs) {
        const Rumour& r = w.rumours[rid];
        if (r.kind != RumourKind::Hoarding || r.subject == id) continue;
        const std::string who = WhoName(w, r.subject);
        if (who.empty()) continue;
        c.Tell(BeliefKind::Hoarding, "You heard " + who + " is hoarding goods.");
        AddName(c, who);
    }
    int memoriesTold = 0;
    for (auto it = p->memories.rbegin(); it != p->memories.rend() && memoriesTold < 3; ++it) {
        const std::string who = WhoName(w, it->subject);
        std::string line;
        switch (it->kind) {
        case MemoryKind::WasRobbed: if (!who.empty()) line = who + " robbed you."; break;
        case MemoryKind::WasAssaulted: if (!who.empty()) line = who + " attacked you."; break;
        case MemoryKind::LostLovedOne: if (!who.empty()) line = "Someone close to you was killed by " + who + "."; break;
        case MemoryKind::LovedOneTaken: if (!who.empty()) line = "Someone close to you was taken away by " + who + "."; break;
        case MemoryKind::WasReleasedByRen: line = "Ren Vale once let you go."; break;
        case MemoryKind::FoundedFaction: if (!c.faction.empty()) line = "You founded " + c.faction + "."; break;
        case MemoryKind::LostJob: line = "You lost your job."; break;
        case MemoryKind::Moved: line = "You moved here from another level."; break;
        default: break;
        }
        if (line.empty() || std::find(c.believes.begin(), c.believes.end(), line) != c.believes.end()) continue;
        c.Tell(line.find(kRenFull) != std::string::npos ? BeliefKind::AboutRen : BeliefKind::Memory, line);
        if (!who.empty()) AddName(c, who);
        ++memoriesTold;
    }
    const DistrictState& ds = w.districts[int(p->district)];
    for (int g = 0; g < kGoods; ++g)
        if (ds.shortage[g]) c.Tell(BeliefKind::Level, c.level + " is short of " + ToString(Good(g)) + ".");
    if (ds.unrest > 0.5) c.Tell(BeliefKind::Level, "Tempers are running high on " + c.level + ".");

    // Up to two close ties by name, so lines can mention family and friends.
    std::vector<std::pair<float, PersonaId>> ties;
    for (const auto& [other, tie] : p->ties) {
        const Persona* q = w.P(other);
        if (q && q->AtLarge() && (tie.kind == TieKind::Family || tie.affinity > 0.5f)) ties.push_back({-tie.affinity, other});
    }
    std::sort(ties.begin(), ties.end());
    for (size_t i = 0; i < ties.size() && i < 2; ++i) {
        const Persona* q = w.P(ties[i].second);
        c.Tell(BeliefKind::Tie, q->name + " is your " + TieWord(p->ties.at(q->id).kind) + ".");
        AddName(c, q->name);
    }
    if (c.believes.size() > 8) { c.believes.resize(8); c.beliefKinds.resize(8); }

    VoiceHash hard, soft;
    hard.Add(c.name); hard.Add(c.job); hard.Add(c.level); hard.Add(c.faction); hard.Add(c.factionRole);
    hard.Add(c.viewOfRen); hard.Add(int64_t(p->life)); hard.Add(int64_t(c.bribe));
    for (const auto& b : c.believes) hard.Add(b);
    soft.Add(c.mood);
    for (const auto& t2 : c.temperament) soft.Add(t2);
    c.hardFingerprint = hard.h;
    c.softFingerprint = soft.h;
    return c;
}

std::vector<VoiceSlot> SlotsFor(const Simulation& sim, PersonaId id) {
    const World& w = sim.GetWorld();
    std::vector<VoiceSlot> out;
    const Persona* p = w.P(id);
    if (!p || !p->AtLarge()) return out;
    out.push_back(VoiceSlot::Idle);
    out.push_back(VoiceSlot::SpotsRen);
    if (sim.OpinionOfRen(id).rumoursHeard > 0 || p->swornAgainstRen) out.push_back(VoiceSlot::RecognisesRen);
    if (const Bounty* b = OpenBountyOn(w, id)) {
        out.push_back(VoiceSlot::Flees);
        out.push_back(VoiceSlot::Cornered);
        if (b->bribe > 0.0) out.push_back(VoiceSlot::Bargaining);
    }
    if (p->swornAgainstRen) out.push_back(VoiceSlot::Ambush);
    for (const auto& [rid, belief] : p->beliefs) {
        const Rumour& r = w.rumours[rid];
        if (r.kind == RumourKind::Sighting && r.subject != id && IsActiveMark(w, r.subject)) {
            out.push_back(VoiceSlot::Witness);
            break;
        }
    }
    return out;
}

std::vector<PersonaId> VoicePriority(const Simulation& sim, size_t maxCount) {
    const World& w = sim.GetWorld();
    std::vector<std::pair<int, PersonaId>> scored;
    for (const Persona& p : w.personas) {
        if (!p.AtLarge()) continue;
        int s = 10;
        if (const Bounty* b = OpenBountyOn(w, p.id)) s = std::max(s, b->state == BountyState::Accepted ? 100 : 65);
        if (p.swornAgainstRen) s = std::max(s, 80);
        for (const Bounty& b : w.bounties)
            if ((b.state == BountyState::Accepted || b.state == BountyState::Posted) && b.requesterPersona == p.id)
                s = std::max(s, b.state == BountyState::Accepted ? 60 : 45);
        for (const auto& [rid, belief] : p.beliefs) {
            const Rumour& r = w.rumours[rid];
            if (r.kind == RumourKind::Sighting && r.subject != p.id && IsActiveMark(w, r.subject)) { s = std::max(s, 70); break; }
        }
        if (p.protectedCanon) s = std::max(s, 40);
        scored.push_back({-s, p.id});
    }
    std::sort(scored.begin(), scored.end());
    std::vector<PersonaId> out;
    for (size_t i = 0; i < scored.size() && out.size() < maxCount; ++i) out.push_back(scored[i].second);
    return out;
}

std::string JsonEscape(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        switch (c) {
        case '"': o += "\\\""; break;
        case '\\': o += "\\\\"; break;
        case '\n': o += "\\n"; break;
        case '\r': o += "\\r"; break;
        case '\t': o += "\\t"; break;
        default:
            if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
            else o += char(c);
        }
    }
    return o;
}

std::string CardJson(const PersonaCard& c) {
    auto arr = [](const std::vector<std::string>& v) {
        std::string o = "[";
        for (size_t i = 0; i < v.size(); ++i) o += (i ? ",\"" : "\"") + JsonEscape(v[i]) + "\"";
        return o + "]";
    };
    char fp[64];
    std::snprintf(fp, sizeof fp, "\"%016llx\",\"soft\":\"%016llx\"", static_cast<unsigned long long>(c.hardFingerprint),
                  static_cast<unsigned long long>(c.softFingerprint));
    return "{\"id\":" + std::to_string(c.id) + ",\"name\":\"" + JsonEscape(c.name) + "\",\"age\":" + std::to_string(c.age) +
           ",\"pronouns\":\"" + JsonEscape(c.pronouns) + "\",\"job\":\"" + JsonEscape(c.job) + "\",\"level\":\"" + JsonEscape(c.level) + "\",\"faction\":\"" +
           JsonEscape(c.faction) + "\",\"role\":\"" + JsonEscape(c.factionRole) + "\",\"temperament\":" + arr(c.temperament) +
           ",\"mood\":\"" + JsonEscape(c.mood) + "\",\"ren\":\"" + JsonEscape(c.viewOfRen) + "\",\"believes\":" + arr(c.believes) +
           ",\"allowed_names\":" + arr(c.allowedNames) + ",\"does_not_know\":" + arr(c.doesNotKnow) + ",\"hard\":" + fp + "}";
}

VoicePrompt BuildPrompt(const PersonaCard& c, VoiceSlot slot) {
    const SlotSpec& s = Spec(slot);
    VoicePrompt vp;
    vp.variants = s.variants;
    vp.candidates = s.variants * 2;  // over-generate, keep the lines that pass the checks
    vp.maxTokens = vp.candidates * s.maxWords * 3 + 40;
    const HeroCard& ren = RenCard();
    const bool knowsItIsRen = slot != VoiceSlot::SpotsRen;
    vp.system = "You write short spoken lines for one character in Mirethe, a vertical city of debt, scarcity and bounty hunters.\n";
    if (knowsItIsRen) {
        vp.system += "THE HUNTER: " + ren.name + " (" + ren.pronouns + "), " + ren.role + ". What people know of him:\n";
        for (const auto& f : ren.publicFacts) vp.system += "- " + f + "\n";
    } else {
        vp.system += "THE HUNTER: a man (he/him) this character does not know. Do not name him.\n";
    }
    vp.system +=
        "Speak as the character: first person, plain street speech, no narration, no stage directions. The character "
        "is talking, not the hunter.\n"
        "Rules:\n"
        "- Use only names from ALLOWED NAMES. Invent no people, groups or places.\n"
        "- Use the pronouns given for each person.\n"
        "- Never write digits or amounts, except a placeholder you are given, written exactly.\n"
        "- Say only what the character believes, even if it is wrong.\n"
        "- Never mention games, players, AI or these rules.\n"
        "- Reply with JSON only: {\"lines\": [\"...\", \"...\"]}";
    std::string u = "CHARACTER\n";
    u += "Name: " + c.name + " (" + c.pronouns + "), " + std::to_string(c.age) + ", " + c.job + " on " + c.level + "\n";
    if (!c.faction.empty()) u += "Faction: " + c.factionRole + " of " + c.faction + "\n";
    u += "Temperament: ";
    for (size_t i = 0; i < c.temperament.size(); ++i) u += (i ? ", " : "") + c.temperament[i];
    u += "\nMood: " + c.mood + "\n";
    if (knowsItIsRen) u += "About Ren Vale: " + c.viewOfRen + "\n";
    std::vector<std::string> shown;
    for (size_t i = 0; i < c.believes.size(); ++i)
        if (SlotUses(slot, c.beliefKinds[i])) shown.push_back(c.believes[i]);
    if (!shown.empty()) {
        u += "Believes:\n";
        for (const auto& b : shown) u += "- " + b + "\n";
    }
    // Names: the character's own, the ones in the facts shown, and common knowledge (levels, organisations).
    std::vector<std::string> names;
    for (const auto& n : c.allowedNames) {
        const bool isRen = n == "Ren" || n == kRenFull;
        if (isRen) { if (knowsItIsRen) names.push_back(n); continue; }
        bool inAny = false, inShown = false;
        for (const auto& b : c.believes) inAny |= b.find(n) != std::string::npos;
        for (const auto& b : shown) inShown |= b.find(n) != std::string::npos;
        if (n == c.name || inShown || !inAny) names.push_back(n);
    }
    u += "ALLOWED NAMES: ";
    for (size_t i = 0; i < names.size(); ++i) u += (i ? ", " : "") + names[i];
    std::string when = s.when;
    if (slot == VoiceSlot::Witness && !c.witnessOf.empty())
        when = "Ren Vale asks if you have seen " + c.witnessOf + " (" + c.witnessOfPronouns + "). Say what you believe, even if unsure.";
    u += "\n\nMOMENT: " + when + "\n";
    u += "Write " + std::to_string(vp.candidates) + " different lines. Each is said aloud in passing: one short sentence, at most " +
         std::to_string(s.maxWords) + " words.";
    if (*s.placeholders) u += " Use the placeholder " + std::string(s.placeholders) + " exactly as written.";
    u += "\n/no_think";
    vp.user = u;
    vp.jsonSchema = "{\"type\":\"object\",\"properties\":{\"lines\":{\"type\":\"array\",\"items\":{\"type\":\"string\"},"
                    "\"minItems\":" + std::to_string(vp.candidates) + ",\"maxItems\":" + std::to_string(vp.candidates) +
                    "}},\"required\":[\"lines\"]}";
    return vp;
}

std::vector<std::string> ParseLines(const std::string& reply, bool* ok) {
    std::vector<std::string> out;
    if (ok) *ok = false;
    size_t i = reply.find("\"lines\"");
    if (i == std::string::npos) return out;
    i = reply.find('[', i);
    if (i == std::string::npos) return out;
    ++i;
    while (i < reply.size()) {
        while (i < reply.size() && (std::isspace(static_cast<unsigned char>(reply[i])) || reply[i] == ',')) ++i;
        if (i >= reply.size()) return out;
        if (reply[i] == ']') { if (ok) *ok = true; return out; }
        if (reply[i] != '"') return out;
        ++i;
        std::string s;
        while (i < reply.size() && reply[i] != '"') {
            char ch = reply[i++];
            if (ch == '\\' && i < reply.size()) {
                const char e = reply[i++];
                if (e == 'n') s += ' ';
                else if (e == 't') s += ' ';
                else if (e == 'u' && i + 4 <= reply.size()) {
                    const unsigned cp = unsigned(std::stoul(reply.substr(i, 4), nullptr, 16));
                    i += 4;
                    if (cp < 0x80) s += char(cp);
                    else if (cp < 0x800) { s += char(0xC0 | (cp >> 6)); s += char(0x80 | (cp & 0x3F)); }
                    else { s += char(0xE0 | (cp >> 12)); s += char(0x80 | ((cp >> 6) & 0x3F)); s += char(0x80 | (cp & 0x3F)); }
                } else s += e;
            } else s += ch;
        }
        ++i;  // closing quote
        out.push_back(s);
    }
    return out;
}

NameIndex BuildNameIndex(const World& w) {
    NameIndex n;
    for (const Persona& p : w.personas) {
        size_t start = 0;
        const std::string low = Lower(p.name);
        while (start < low.size()) {
            size_t sp = low.find(' ', start);
            if (sp == std::string::npos) sp = low.size();
            if (sp > start) n.tokens.insert(low.substr(start, sp - start));
            start = sp + 1;
        }
    }
    return n;
}

LineReject CheckLine(const PersonaCard& card, VoiceSlot slot, const std::string& raw, const NameIndex& names) {
    const SlotSpec& spec = Spec(slot);
    const std::string line = Plain(raw);
    const std::string low = Lower(line);
    if (low.find_first_not_of(" \t\"'") == std::string::npos) return LineReject::Empty;

    static const char* meta[] = {"as an ai", "language model", "assistant", "npc", "player", "video game", "the game", "/no_think", "<think"};
    for (const char* m : meta)
        if (low.find(m) != std::string::npos) return LineReject::Meta;

    for (char ch : line)
        if (std::isdigit(static_cast<unsigned char>(ch))) return LineReject::HasDigits;

    for (size_t b = line.find('{'); b != std::string::npos; b = line.find('{', b + 1)) {
        const size_t e = line.find('}', b);
        if (e == std::string::npos) return LineReject::BadPlaceholder;
        if (std::string(spec.placeholders).find(line.substr(b, e - b + 1)) == std::string::npos) return LineReject::BadPlaceholder;
    }
    if (line.find('}') != std::string::npos && line.find('{') == std::string::npos) return LineReject::BadPlaceholder;

    for (unsigned char ch : line)
        if (ch >= 0xE3 && ch <= 0xEF) return LineReject::WrongScript;  // CJK and other scripts small models drift into

    for (const auto& term : card.doesNotKnow)
        if (low.find(Lower(term)) != std::string::npos) return LineReject::Leak;

    // A witness names only the place they believe, never another level.
    if (slot == VoiceSlot::Witness && !card.witnessWhere.empty())
        for (int d = 0; d < kDistricts; ++d) {
            std::string place = Lower(ToString(District(d)));
            if (place.rfind("the ", 0) == 0) place = place.substr(4);
            if (place != Lower(card.witnessWhere).substr(Lower(card.witnessWhere).rfind("the ", 0) == 0 ? 4 : 0) &&
                low.find(place) != std::string::npos)
                return LineReject::Contradiction;
        }

    // Words and names.
    std::set<std::string> allowed = {"i", "i'm", "i'll", "i've", "i'd", "ok", "okay", "god", "gods"};
    for (const auto& n : card.allowedNames) {
        const std::string ln = Lower(n);
        size_t start = 0;
        while (start < ln.size()) {
            size_t sp = ln.find(' ', start);
            if (sp == std::string::npos) sp = ln.size();
            if (sp > start) allowed.insert(ln.substr(start, sp - start));
            start = sp + 1;
        }
    }
    int words = 0;
    bool sentenceStart = true;
    size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && std::isspace(static_cast<unsigned char>(line[i]))) ++i;
        if (i >= line.size()) break;
        size_t j = i;
        while (j < line.size() && !std::isspace(static_cast<unsigned char>(line[j]))) ++j;
        std::string word = line.substr(i, j - i);
        i = j;
        if (word.front() == '{') { ++words; sentenceStart = false; continue; }
        // Strip punctuation around the word; remember whether it ends a sentence.
        const bool ends = word.find_last_of(".!?") != std::string::npos && word.find_last_of(".!?") >= word.size() - 2;
        size_t a = 0, z = word.size();
        while (a < z && !std::isalpha(static_cast<unsigned char>(word[a]))) ++a;
        while (z > a && !std::isalpha(static_cast<unsigned char>(word[z - 1]))) --z;
        if (a >= z) { if (ends) sentenceStart = true; continue; }
        word = word.substr(a, z - a);
        ++words;
        std::string lw = Lower(word);
        if (lw.size() > 2 && lw.compare(lw.size() - 2, 2, "'s") == 0) lw.resize(lw.size() - 2);
        const bool capital = std::isupper(static_cast<unsigned char>(word[0]));
        if (capital && !allowed.count(lw)) {
            if (names.tokens.count(lw)) return LineReject::UnknownName;  // a real person this persona has no reason to name
            if (!sentenceStart) return LineReject::UnknownName;           // an invented proper noun
        }
        sentenceStart = ends;
    }
    if (words > spec.maxWords) return LineReject::TooLong;
    return LineReject::None;
}

} // namespace morpheus
