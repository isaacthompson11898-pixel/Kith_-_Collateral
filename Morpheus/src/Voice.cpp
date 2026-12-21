// Morpheus Voice: speaker cards, line specs, prompts and line checks. See VOICE.md.
// Unity-build safe: internal helpers live in voice_detail and use names no other file uses.
#include "morpheus/Voice.h"

#include "Systems.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace morpheus {
namespace voice_detail {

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

/** Typographic punctuation to ASCII, so every check sees one spelling. Other non-ASCII stays. */
std::string Plain(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = s[i];
        if (c == 0xE2 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0x80) {
            const unsigned char d = s[i + 2];
            if (d == 0x98 || d == 0x99) { out += '\''; i += 2; continue; }
            if (d == 0x9C || d == 0x9D) { out += '"'; i += 2; continue; }
            if (d == 0x93 || d == 0x94) { out += " - "; i += 2; continue; }
            if (d == 0xA6) { out += "..."; i += 2; continue; }
        }
        out += char(c);
    }
    return out;
}

std::vector<std::string> SplitWords(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char ch : s) {
        if (std::isspace(static_cast<unsigned char>(ch))) {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else cur += ch;
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

void AddTokens(std::set<std::string>& set, const std::string& name) {
    for (const auto& t : SplitWords(Lower(name))) set.insert(t);
}

const char* const kLevelWords[] = {"foundation", "undertrack", "docks", "freightline", "halo", "glasswater"};

/** Level words that belong to a district (for the speaker's own level and the contradiction check). */
std::vector<std::string> LevelWordsOf(District d) {
    switch (d) {
    case District::Foundation: return {"foundation"};
    case District::Undertrack: return {"undertrack"};
    case District::Docks: return {"docks", "freightline"};
    case District::HaloRow: return {"halo"};
    default: return {"glasswater"};
    }
}

const char* HabitOf(const char* trait) {
    const std::string t = trait;
    if (t == "bold") return "gives orders";
    if (t == "timid") return "short lines that trail off";
    if (t == "greedy") return "talks about price";
    if (t == "kind") return "worries about people they know";
    if (t == "cold") return "clipped, few words";
    if (t == "short-tempered") return "swears";
    if (t == "talkative") return "adds a second thought";
    if (t == "quiet") return "says as little as possible";
    if (t == "loyal") return "speaks for their own people";
    return "plain and steady";
}

bool KnowsRensFace(const World& w, const Persona& p) {
    for (const Memory& m : p.memories)
        if (m.subject == kRen) return true;
    int heard = 0;
    for (const auto& [rid, belief] : p.beliefs) heard += w.rumours[rid].subject == kRen;
    return heard >= 2;  // a name heard often enough on the stairs becomes a face
}

} // namespace voice_detail

using namespace voice_detail;

// ---------------------------------------------------------------------------------------------
// Names and cards
// ---------------------------------------------------------------------------------------------

std::string PlacePhrase(District d) {
    // The bare name, for when no ward is known: the model writes the preposition ("at {where}").
    switch (d) {
    case District::Foundation: return "Foundation";
    case District::Undertrack: return "the Undertrack";
    case District::Docks: return "the Docks";
    case District::HaloRow: return "Halo Row";
    default: return "Glasswater";
    }
}

const char* ToString(Listener l) {
    static const char* n[] = {"Ren", "a neighbour", "yourself", "the crowd"};
    return n[int(l)];
}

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

SpeakerCard BuildSpeaker(const Simulation& sim, PersonaId id) {
    const World& w = sim.GetWorld();
    SpeakerCard c;
    const Persona* p = w.P(id);
    if (!p) return c;
    c.id = id;
    c.name = p->name;
    c.pronouns = PronounsFor(p->name);
    c.age = p->age;
    c.job = ToString(p->job);
    c.level = ToString(p->district);
    c.protectedCast = p->protectedCanon;
    if (const Faction* f = w.F(p->faction)) {
        c.faction = f->name;
        c.factionRole = f->leader == id ? "leader" : "member";
    }
    // The three strongest traits, as speech habits.
    const Traits& t = p->traits;
    std::vector<std::pair<float, const char*>> traits = {
        {t.boldness - 0.5f, "bold"}, {0.5f - t.boldness, "timid"}, {t.greed - 0.5f, "greedy"},
        {t.empathy - 0.5f, "kind"},  {0.5f - t.empathy, "cold"},   {t.temper - 0.5f, "short-tempered"},
        {t.sociability - 0.5f, "talkative"}, {0.5f - t.sociability, "quiet"}, {t.loyalty - 0.5f, "loyal"}};
    std::sort(traits.begin(), traits.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (size_t i = 0; i < traits.size() && c.habits.size() < 3; ++i)
        if (traits[i].first > 0.15f) c.habits.push_back(HabitOf(traits[i].second));
    if (c.habits.empty()) c.habits.push_back(HabitOf("steady"));

    // Mood from what the sim already tracks: hunger, debt, grievance, a recent blow, a restless level.
    std::vector<std::string> mood;
    if (p->hunger > 0.6f) mood.push_back("hungry");
    if (p->missedPayments > 0) mood.push_back("behind on Ledger payments");
    if (p->grievance > 0.55f) mood.push_back("angry");
    for (auto it = p->memories.rbegin(); it != p->memories.rend(); ++it) {
        if (w.shift - it->shift > w.tuning.shifts_per_day * 7) break;
        if (it->valence < -0.5f) { mood.push_back("shaken by something recent"); break; }
    }
    if (w.districts[int(p->district)].unrest > 0.5) mood.push_back("on edge");
    if (mood.size() > 2) mood.resize(2);
    if (mood.empty()) mood.push_back("getting by");
    for (size_t i = 0; i < mood.size(); ++i) c.mood += (i ? ", " : "") + mood[i];
    return c;
}

void Fingerprint(LineSpec& s, PersonaId speaker) {
    VoiceHash h;
    h.Add(int64_t(speaker));
    h.Add(s.kind);
    h.Add(int64_t(s.listener));
    h.Add(int64_t(s.knowsRen));
    h.Add(s.situation);
    h.Add(s.intent);
    for (const auto& f : s.facts) h.Add(f);
    for (const auto& [k, v] : s.fills) {
        h.Add(k);
        if (k != "{bribe}") h.Add(v);  // amounts are display-time: changing one never stales a line
    }
    s.fingerprint = h.h;
}

// ---------------------------------------------------------------------------------------------
// Crowd barks
// ---------------------------------------------------------------------------------------------

std::vector<LineSpec> CrowdBarks(const Simulation& sim, PersonaId id) {
    const World& w = sim.GetWorld();
    std::vector<LineSpec> out;
    const Persona* p = w.P(id);
    if (!p || !p->AtLarge() || p->protectedCanon) return out;
    const DistrictState& ds = w.districts[int(p->district)];

    LineSpec idle;
    idle.kind = "bark.idle";
    idle.listener = p->traits.sociability > 0.5f ? Listener::Neighbour : Listener::Self;
    idle.knowsRen = false;
    idle.situation = "An ordinary moment in the speaker's day on their own level. No hunter is involved.";
    idle.intent = "Grumble or remark about your day. Use one fact at most.";
    for (int g = 0; g < kGoods; ++g)
        if (ds.shortage[g]) idle.facts.push_back(std::string("We're short of ") + ToString(Good(g)) + " down here.");
    if (!ds.purifierOnline) idle.facts.push_back("The purifier's down.");
    if (ds.unrest > 0.5) idle.facts.push_back("People on this level are angry.");
    if (p->missedPayments > 0) idle.facts.push_back("I'm behind on what I owe the Ledger.");
    if (p->hunger > 0.6f) idle.facts.push_back("I haven't eaten properly in days.");
    for (const auto& [rid, belief] : p->beliefs)
        if (w.rumours[rid].kind == RumourKind::Hoarding && w.rumours[rid].subject != id) {
            idle.facts.push_back("Someone on this level is sitting on stock while we go without.");
            break;
        }
    if (idle.facts.size() > 3) idle.facts.resize(3);
    idle.maxWords = 14;
    out.push_back(idle);

    LineSpec spots;
    spots.kind = "bark.spots_ren";
    spots.listener = Listener::Self;
    spots.knowsRen = false;
    spots.situation = "A Ledger bounty hunter the speaker doesn't know walks past.";
    spots.intent = "React in a few words to a hunter passing by: wary, scornful or afraid.";
    spots.maxWords = 12;
    spots.templated = IsTemplatedKind(spots.kind);
    out.push_back(spots);

    if (KnowsRensFace(w, *p)) {
        LineSpec rec;
        rec.kind = "bark.recognises_ren";
        rec.listener = Listener::Ren;
        rec.situation = "The speaker recognises Ren Vale coming towards them.";
        // The latest thing heard about Ren, as the speaker would say it.
        for (auto it = p->beliefs.rbegin(); it != p->beliefs.rend(); ++it) {
            const Rumour& r = w.rumours[it->first];
            if (r.subject != kRen) continue;
            const Persona* victim = w.P(r.about);
            if (!victim) continue;
            RumourKind k = r.kind;
            if (it->second.distorted && k == RumourKind::RenBroughtIn) k = RumourKind::RenKilled;
            if (k == RumourKind::RenKilled) rec.facts.push_back("I heard you killed {victim}.");
            else if (k == RumourKind::RenBroughtIn) rec.facts.push_back("I heard you brought {victim} in alive.");
            else if (k == RumourKind::RenReleased) rec.facts.push_back("I heard you let {victim} go for a bribe.");
            else continue;
            rec.fills["{victim}"] = victim->name;
            rec.fillPronouns["{victim}"] = PronounsFor(victim->name);
            rec.allowed.insert("{victim}");
            break;
        }
        const Opinion o = sim.OpinionOfRen(id);
        if (p->grudgeRen > 0.4f) rec.intent = "Let him know you haven't forgotten what he did. No threats you can't back.";
        else if (o.fear > 0.4f) rec.intent = "Keep him at a distance; you want no trouble.";
        else if (o.respect > 0.3f) rec.intent = "Give him a grudging nod.";
        else rec.intent = "Size him up out loud.";
        rec.maxWords = 14;
        out.push_back(rec);
    }
    for (auto& s : out) Fingerprint(s, id);
    return out;
}

// ---------------------------------------------------------------------------------------------
// Prompts
// ---------------------------------------------------------------------------------------------

const std::vector<std::string>& Examples(const std::string& kind) {
    // DRAFT for Isaac's approval (VOICE_REVIEW.md section 7, extended). Written to the style guide:
    // no names (fill-ins only), Ren addressed as "you", "Vale" or "hunter", no numbers.
    static const std::map<std::string, std::vector<std::string>> table = {
        {"bark.idle", {"Purifier's down again. Boil it twice and hope.", "Ledger wants its marker this week. I want a week off.",
                       "Shift's done and I'm still hungry.", "Rations got thinner. Nobody says why."}},
        {"bark.spots_ren", {"Ledger's dog on the stairs. Eyes down.", "Hunter. Somebody's night just got worse.",
                            "Keep walking. Not looking. Not here."}},
        {"bark.recognises_ren", {"Vale. I heard what happened to {victim}.", "That's Vale. The one with a price.",
                                 "I'm nobody, Vale. Keep walking."}},
        {"hook", {"{mark} took what wasn't theirs. Bring them in, hunter.", "You want work? {mark}. Find them before they're gone.",
                  "I can't sleep while {mark} walks around free."}},
        {"witness.tells", {"{mark}? Over at {where}. Saw them myself.", "Try {where}. That's where {mark} went.",
                           "{where}, hunter. Not long ago."}},
        {"witness.unsure", {"Might've been {mark}, over at {where}. Light was bad.", "I think {where}. Don't hold me to it."}},
        {"witness.cold", {"{mark}? Not round here. Try someone who cares.", "Never seen {mark}. Whoever sent you was wrong."}},
        {"witness.stale", {"{mark} was at {where}, but that was days back.", "Days ago, at {where}. Could be anywhere now."}},
        {"witness.refuses", {"{mark}'s a friend. Find someone else to ask.", "I don't sell out my own. Move on, hunter."}},
        {"witness.trade", {"Bring me {good} and I'll tell you where {mark} went.", "We're short of {good}. Fix that and I'll talk."}},
        {"mark.spotted", {"Not today, hunter!", "Move! Out of my way!", "The Ledger can have my bones first!"}},
        {"mark.cornered", {"All right. All right. You've got me.", "We were starving. Write that on your little form.",
                           "Whatever they pay you, it's not enough to be their dog."}},
        {"mark.bargain", {"{bribe}. All I've got. Tell them I got away.", "Take {bribe} and lose my face. The Ledger never needs to know.",
                          "{bribe}, hunter. Your debt won't ask where it came from."}},
        {"mark.captured", {"Fine. Walk me to the lift.", "Tell my people I didn't run.", "You'll wear a collar like this one day, Vale."}},
        {"mark.released", {"I won't forget this, Vale.", "Gone. You never saw me."}},
        {"requester.captured", {"You got {mark}? Then I can sleep.", "Good. Let the Ledger have them."}},
        {"requester.killed", {"Dead? I wanted them to answer for it.", "It's done, then. I won't cry for {mark}."}},
        {"requester.released", {"You let {mark} walk? For what, a bribe?", "I paid for justice, hunter, not for this."}},
        {"kin.killed", {"This is for {victim}, Vale.", "You don't remember {victim}. I do.", "You sold {victim} for a fee. I'm doing you for free."}},
        {"kin.captured", {"{victim} fed this whole stair. Remember that.", "Bring {victim} back, Vale. Please."}},
    };
    static const std::vector<std::string> none;
    const auto it = table.find(kind);
    return it == table.end() ? none : it->second;
}

bool IsTemplatedKind(const std::string& kind) {
    // The second review rated these the flattest: a passer-by's mutter, a mark bolting, the requester's
    // reaction. Authored lines do them better and cost nothing. A model profile may lift this later.
    static const std::set<std::string> kinds = {"bark.spots_ren", "bark.gossip", "mark.spotted", "requester.captured", "requester.killed",
                                                "requester.released"};
    return kinds.count(kind) > 0;
}

std::vector<std::string> TemplateLines(const LineSpec& spec) {
    if (spec.kind == "bark.gossip") return spec.facts;  // a skeleton's rumour is already the line (STREAMING.md 5.2)
    // DRAFT for Isaac. Keyed "kind/stance" first, then "kind". Same style guide as the examples.
    static const std::map<std::string, std::vector<std::string>> table = {
        {"bark.spots_ren", {"Hunter. Eyes down.", "Ledger's dog. Keep walking.", "Somebody's getting collected tonight.",
                            "Don't look. He's working."}},
        {"mark.spotted", {"No. Not me. Not today!", "Hunter! Move!", "Out of my way!", "They sent a hunter? Run!"}},
        {"requester.captured", {"Alive. Good. Let the Ledger have {mark}.", "So {mark} answers for it. That's all I wanted.",
                                "You got {mark}? Then I can sleep."}},
        {"requester.killed/shaken", {"Dead? I wanted {mark} to answer for it, not this.", "I didn't ask for a body, hunter."}},
        {"requester.killed/cold", {"{mark}'s done, then. Good.", "That settles it. Don't expect me to mourn."}},
        {"requester.killed", {"It's done, then. I won't cry for {mark}."}},
        {"requester.released", {"You let {mark} walk for money? I won't forget that.", "I paid for a hunter, not a bargain."}},
        {"witness.tells", {"Try {where}. That's where {mark} went."}},
        {"witness.unsure", {"I think {where}. Don't hold me to it."}},
        {"witness.stale", {"{mark} was at {where}, but that was days back."}},
        {"witness.cold", {"Never seen {mark} round here."}},
        {"witness.refuses", {"I don't sell out {mark}. Move on, hunter.", "Not {mark}. Ask someone else."}},
        {"witness.trade", {"Bring {good} and I'll tell you where {mark} went."}},
        {"mark.cornered/defiant", {"Whatever they pay you, it's not enough to be their dog."}},
        {"mark.cornered/begs", {"Please. Let me go. I'll never come back here."}},
        {"mark.cornered", {"All right. You've got me."}},
        {"mark.bargain", {"{bribe}. All I've got. Tell them I got away."}},
        {"mark.captured", {"Fine. Walk me to the lift."}},
        {"mark.released", {"Gone. You never saw me."}},
        {"kin.killed", {"You don't remember {victim}. I do."}},
        {"kin.captured", {"Bring {victim} back, Vale. Please."}},
        {"hook", {"You want work? {mark}. Find them before they're gone."}},
    };
    std::vector<std::string> out;
    for (const std::string& key : {spec.kind + "/" + spec.stance, spec.kind}) {
        const auto it = table.find(key);
        if (it == table.end()) continue;
        for (const std::string& t : it->second) {
            bool fits = true;
            std::set<std::string> used;
            for (size_t b = t.find('{'); b != std::string::npos && fits; b = t.find('{', b + 1)) {
                const std::string f = t.substr(b, t.find('}', b) - b + 1);
                fits = spec.allowed.count(f) > 0;
                used.insert(f);
            }
            for (const auto& r : spec.required) fits = fits && used.count(r);
            if (fits) out.push_back(t);
        }
        if (!out.empty()) break;
    }
    return out;
}

bool FitsStance(const LineSpec& spec, const std::string& raw) {
    struct Rule { std::vector<const char*> any, none; };
    static const std::map<std::string, Rule> rules = {
        {"begs", {{"please", "let me", "beg", "mercy", "need", "don't", "have to", "spare", "i'll", "family", "kids"},
                  {"dog", "make me", "try it", "come on then"}}},
        {"defiant", {{}, {"please", "beg", "mercy", "sorry"}}},
        {"bitter", {{}, {"please", "beg", "mercy"}}},
        {"resigned", {{}, {"i'm free", "thank", "thanks"}}},
        {"relieved", {{}, {"got me", "has me", "have me", "taken", "caught", "done for", "it's over", "the lift", "chains", "a lie"}}},
        {"refuses", {{"n't", "not", "no", "nothing", "never", "won't", "own"}, {"saw", "went", "heading", "last seen"}}},
        {"cold", {{"n't", "not", "no", "never", "nobody", "nothing"}, {}}},
        {"unsure", {{"think", "maybe", "might", "not sure", "could", "reckon", "guess", "perhaps", "light", "hold me"}, {}}},
        {"stale", {{"days", "ago", "back", "while", "last", "old", "since", "long"}, {}}},
        {"tells", {{}, {"maybe", "might", "not sure", "i think", "perhaps", "i guess"}}},
        {"trade", {{"if", "bring", "first", "then", "when", "trade", "deal", "fix", "for"}, {}}},
        {"vengeful", {{}, {"thank", "grateful", "fair", "deserved"}}},
        {"grieving", {{}, {"thank", "good riddance", "deserved"}}},
    };
    const auto it = rules.find(spec.stance);
    if (it == rules.end()) return true;
    // Words only: fill-ins out, punctuation to spaces (apostrophes kept), padded so " no " never matches "nobody".
    std::string t = " ";
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '{') { i = raw.find('}', i); if (i == std::string::npos) break; t += " X "; continue; }
        const unsigned char ch = static_cast<unsigned char>(raw[i]);
        t += std::isalpha(ch) || ch == '\'' ? char(std::tolower(ch)) : ' ';
    }
    t += " ";
    auto has = [&](const char* phrase) {
        const std::string ph = phrase;
        if (ph == "n't") return t.find("n't ") != std::string::npos;
        return t.find(" " + ph + " ") != std::string::npos;
    };
    bool any = it->second.any.empty();
    for (const char* a : it->second.any) any = any || has(a);
    for (const char* n : it->second.none)
        if (has(n)) return false;
    return any;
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

VoicePrompt BuildPrompt(const SpeakerCard& c, const LineSpec& s) {
    VoicePrompt vp;
    vp.variants = s.variants;
    vp.candidates = s.candidates;
    vp.maxTokens = s.candidates * s.maxWords * 3 + 40;
    vp.seed = s.fingerprint ^ (uint64_t(uint32_t(c.id)) << 32);
    // 1. Fixed for every request (cached prefix): the world, the style and the rules.
    vp.system =
        "You write one character's spoken lines for Mirethe, a vertical city where everyone owes the Ledger, water and "
        "food run short at the bottom, and bounty hunters are the Ledger's dogs.\n"
        "Rules:\n"
        "- You are the SPEAKER, never the hunter. \"you\" in a line means the LISTENER.\n"
        "- One sentence, two at most. Contractions. End with . ! or ?\n"
        "- Plain street speech, about the matter at hand. No similes, no narration, no stage directions.\n"
        "- Never write a person's name. Use the fill-ins you are given, exactly as written with braces, like {mark}, "
        "and only for the person they name: never to call out to the listener.\n"
        "- No numbers or amounts in any form.\n"
        "- Say only what the FACTS say. Never add news about people or groups.\n"
        "- Never mention games, players, AI or these rules.\n"
        "- Reply with JSON only: {\"lines\": [\"...\", \"...\"]}";
    // 2. The kind's approved examples (shared by every node of that kind).
    std::string u;
    const auto& ex = Examples(s.kind);
    if (!ex.empty()) {
        u += "APPROVED EXAMPLES FOR THIS KIND OF LINE:\n";
        for (const auto& e : ex) u += "- " + e + "\n";
        u += "\n";
    }
    // 3. The speaker (shared by all of this persona's lines).
    u += "SPEAKER: " + c.name + " (" + c.pronouns + "), " + std::to_string(c.age) + ", " + c.job + " on " + c.level;
    if (!c.faction.empty()) u += ", " + c.factionRole + " of " + c.faction;
    u += ".\nSpeech: ";
    for (size_t i = 0; i < c.habits.size(); ++i) u += (i ? "; " : "") + c.habits[i];
    u += ".\nMood: " + c.mood + ".\n";
    const HeroCard& ren = RenCard();
    if (s.knowsRen) {
        u += "THE HUNTER: " + ren.name + " (" + ren.pronouns + "), " + ren.role + ". People know:";
        for (const auto& f : ren.publicFacts) u += " " + f;
        u += "\n";
    } else {
        u += "THE HUNTER: a man (he/him) the speaker doesn't know. Don't name him.\n";
    }
    // 4. This line: story, facts, listener, intent, fill-ins.
    u += "\nSTORY: " + s.situation + "\n";
    if (!s.facts.empty()) {
        u += "FACTS (the speaker's own words):\n";
        for (const auto& f : s.facts) u += "- \"" + f + "\"\n";
    }
    u += "LISTENER: " + std::string(ToString(s.listener)) + "\n";
    u += "INTENT: " + s.intent + "\n";
    if (!s.required.empty()) {
        u += "EVERY LINE MUST CONTAIN:";
        for (const auto& r : s.required) u += " " + r;
        u += "\n";
    }
    std::string optional;
    for (const auto& a : s.allowed)
        if (!s.required.count(a)) optional += " " + a;
    if (!optional.empty()) u += "YOU MAY USE:" + optional + "\n";
    if (!s.fillPronouns.empty()) {
        u += "PRONOUNS:";
        for (const auto& [k, v] : s.fillPronouns) u += " " + k + " is " + v + ";";
        u += " \"you\" is the listener.\n";
    }
    u += "\nWrite " + std::to_string(s.candidates) + " different lines in this speaker's voice, at most " +
         std::to_string(s.maxWords) + " words each, each doing what INTENT says.";
    if (!s.required.empty()) {
        u += " Every one of them contains";
        for (const auto& r : s.required) u += " " + r;
        u += ".";
    }
    u += " Vary them: different words, different rhythm. Never copy an example or a fact word for word.";
    vp.user = u;
    vp.jsonSchema = "{\"type\":\"object\",\"properties\":{\"lines\":{\"type\":\"array\",\"items\":{\"type\":\"string\",\"maxLength\":" +
                    std::to_string(s.maxWords * 7) + "},\"minItems\":" + std::to_string(s.candidates) +
                    ",\"maxItems\":" + std::to_string(s.candidates) + "}},\"required\":[\"lines\"]}";
    return vp;
}

// ---------------------------------------------------------------------------------------------
// Checks
// ---------------------------------------------------------------------------------------------

std::vector<std::string> ParseLines(const std::string& reply, bool* ok) {
    std::vector<std::string> out;
    if (ok) *ok = false;
    size_t i = reply.find("\"lines\"");
    if (i == std::string::npos) return out;
    i = reply.find('[', i);
    if (i == std::string::npos) return out;
    ++i;
    auto hex = [](char ch) -> int {
        if (ch >= '0' && ch <= '9') return ch - '0';
        if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
        if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
        return -1;
    };
    while (i < reply.size()) {
        while (i < reply.size() && (std::isspace(static_cast<unsigned char>(reply[i])) || reply[i] == ',')) ++i;
        if (i >= reply.size()) return out;
        if (reply[i] == ']') { if (ok) *ok = true; return out; }
        if (reply[i] != '"') return out;
        ++i;
        std::string s;
        bool closed = false;
        while (i < reply.size()) {
            const char ch = reply[i++];
            if (ch == '"') { closed = true; break; }
            if (ch != '\\' || i >= reply.size()) { s += ch; continue; }
            const char e = reply[i++];
            if (e == 'n' || e == 't' || e == 'r') s += ' ';
            else if (e == 'u') {
                unsigned cp = 0;
                bool good = i + 4 <= reply.size();
                for (int k = 0; good && k < 4; ++k) {
                    const int v = hex(reply[i + k]);
                    if (v < 0) good = false;
                    else cp = cp * 16 + unsigned(v);
                }
                if (!good) return out;  // a malformed escape: the whole reply is bad, never a crash
                i += 4;
                if (cp < 0x80) s += char(cp);
                else if (cp < 0x800) { s += char(0xC0 | (cp >> 6)); s += char(0x80 | (cp & 0x3F)); }
                else { s += char(0xE0 | (cp >> 12)); s += char(0x80 | ((cp >> 6) & 0x3F)); s += char(0x80 | (cp & 0x3F)); }
            } else s += e;
        }
        if (!closed) return out;
        const auto first = s.find_first_not_of(" \t");
        if (first == std::string::npos) continue;  // empty candidate
        s = s.substr(first, s.find_last_not_of(" \t") - first + 1);
        if (std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
    }
    return out;
}

const char* ToString(LineReject r) {
    static const char* n[] = {"ok", "empty", "too_long", "too_many_sentences", "no_ending", "has_number", "unknown_name",
                              "missing_fill", "unknown_fill", "contradiction", "role_slip", "cliche", "world_error",
                              "meta", "wrong_script", "copied", "wrong_pronoun", "bad_punctuation", "wrong_stance"};
    return n[int(r)];
}

NameIndex BuildNameIndex(const World& w) {
    NameIndex n;
    for (const Persona& p : w.personas) AddTokens(n.tokens, p.name);
    return n;
}

LineReject CheckLine(const SpeakerCard& c, const LineSpec& spec, const std::string& raw, const NameIndex& names) {
    const std::string line = Plain(raw);
    const std::string low = Lower(line);
    if (low.find_first_not_of(" \t\"'.") == std::string::npos) return LineReject::Empty;
    for (unsigned char ch : line)
        if (ch >= 0x80) return LineReject::WrongScript;  // only ASCII after typographic punctuation is folded

    static const char* meta[] = {"as an ai", "language model", "assistant", "npc", "player", "video game", "the game",
                                 "no_think", "<think", "fill-in"};
    for (const char* m : meta)
        if (low.find(m) != std::string::npos) return LineReject::Meta;

    // A copy of a fact or an approved example adds nothing: the template already says it.
    auto norm = [](const std::string& t) {
        std::string o;
        for (char ch : Lower(Plain(t)))
            if (std::isalnum(static_cast<unsigned char>(ch)) || ch == '{' || ch == '}') o += ch;
        return o;
    };
    const std::string mine = norm(line);
    for (const auto& f : spec.facts)
        if (norm(f) == mine) return LineReject::Copied;
    for (const auto& e : Examples(spec.kind))
        if (norm(e) == mine) return LineReject::Copied;

    // Fill-ins: known, and every required one present.
    std::set<std::string> used;
    for (size_t b = line.find('{'); b != std::string::npos; b = line.find('{', b + 1)) {
        const size_t e = line.find('}', b);
        if (e == std::string::npos) return LineReject::UnknownFill;
        const std::string f = line.substr(b, e - b + 1);
        if (!spec.allowed.count(f)) return LineReject::UnknownFill;
        used.insert(f);
    }
    if (std::count(line.begin(), line.end(), '}') != std::count(line.begin(), line.end(), '{')) return LineReject::UnknownFill;
    for (const auto& r : spec.required)
        if (!used.count(r)) return LineReject::MissingFill;

    // Punctuation: ".!" and the like, and a fill-in used to call out to the listener ("I'm nobody, {victim}.").
    for (size_t i = 0; i + 1 < line.size(); ++i) {
        const char a = line[i], b = line[i + 1];
        if ((a == '.' && (b == '!' || b == '?')) || ((a == '!' || a == '?' || a == ',') && b == '.')) return LineReject::BadPunctuation;
    }
    for (const auto& f : used)
        for (size_t p = line.find(", " + f); p != std::string::npos; p = line.find(", " + f, p + 1)) {
            const size_t after = line.find_first_not_of(" \"'", p + 2 + f.size());
            if (after == std::string::npos || std::string(".!?").find(line[after]) != std::string::npos) return LineReject::RoleSlip;
        }

    // Words outside fill-ins.
    std::string bare;
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '{') { const size_t e = line.find('}', i); bare += " X"; i = e; continue; }
        bare += line[i];
    }
    // Pronouns: talking to Ren, a third person "he" or "she" can only be the person a fill-in names.
    if (spec.listener == Listener::Ren && !spec.fillPronouns.empty()) {
        bool he = false, she = false, any = false;
        for (const auto& [k, v] : spec.fillPronouns)
            if (used.count(k)) { any = true; he |= v.rfind("he/", 0) == 0; she |= v.rfind("she/", 0) == 0; }
        if (any) {
            static const std::set<std::string> hes = {"he", "him", "his", "himself", "he's", "he'll", "he'd"};
            static const std::set<std::string> shes = {"she", "her", "hers", "herself", "she's", "she'll", "she'd"};
            for (const std::string& wd : SplitWords(Lower(bare))) {
                std::string t;
                for (char ch : wd) if (std::isalpha(static_cast<unsigned char>(ch)) || ch == '\'') t += ch;
                if ((!he && hes.count(t)) || (!she && shes.count(t))) return LineReject::WrongPronoun;
            }
        }
    }
    static const std::set<std::string> numbers = {
        "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve", "thirteen", "fourteen",
        "fifteen", "sixteen", "seventeen", "eighteen", "nineteen", "twenty", "thirty", "forty", "fifty", "sixty", "seventy",
        "eighty", "ninety", "hundred", "hundreds", "thousand", "thousands", "dozen", "million", "credits", "creds", "credit"};
    for (char ch : bare)
        if (std::isdigit(static_cast<unsigned char>(ch))) return LineReject::HasNumber;

    static const char* cliches[] = {"i swear", "'s got a new", "like a knife", "like a blade", "ghost", "predator", "smirk",
                                    "coffee", "shadows"};
    for (const char* k : cliches)
        if (low.find(k) != std::string::npos) return LineReject::Cliche;

    if (low.find("enforcer") != std::string::npos && (c.level == ToString(District::Foundation) || c.level == ToString(District::Undertrack)))
        return LineReject::WorldError;  // no Enforcers below the Docks
    if (low.find("at the ledger") != std::string::npos) return LineReject::WorldError;  // an organisation, not a place

    // Names: the speaker never names themself; otherwise only common knowledge and Ren (if known).
    std::set<std::string> self;
    AddTokens(self, c.name);
    std::set<std::string> ok = {"i", "i'm", "i'll", "i've", "i'd", "ok", "okay", "hunter", "god", "gods", "ledger", "mirethe", "the"};
    static const char* orgs[] = {"quiet", "hand", "ashgate", "cartel", "union", "meridian", "holdings", "enforcers", "enforcer"};
    for (const char* o : orgs) ok.insert(o);
    if (spec.knowsRen) { ok.insert("ren"); ok.insert("vale"); }
    std::set<std::string> levelWords(std::begin(kLevelWords), std::end(kLevelWords));
    if (!spec.placeOnlyViaFill)
        for (const auto& lw : levelWords) ok.insert(lw);

    int words = 0, sentences = 0, wordsInSentence = 0;
    bool sentenceStart = true;
    for (std::string word : SplitWords(bare)) {
        if (word == "-" || word == "--") continue;
        std::string tail = word;
        while (!tail.empty() && std::string("\"')").find(tail.back()) != std::string::npos) tail.pop_back();
        const bool ends = !tail.empty() && std::string(".!?").find(tail.back()) != std::string::npos;
        ++wordsInSentence;
        if (ends) {
            if (wordsInSentence >= 2) ++sentences;  // "{mark}?" on its own is a beat, not a sentence
            wordsInSentence = 0;
        }
        size_t a = 0, z = word.size();
        while (a < z && !std::isalpha(static_cast<unsigned char>(word[a]))) ++a;
        while (z > a && !std::isalpha(static_cast<unsigned char>(word[z - 1]))) --z;
        if (a >= z) { if (word.find('X') != std::string::npos) ++words; sentenceStart = ends || sentenceStart; continue; }
        const std::string core = word.substr(a, z - a);
        ++words;
        std::string lw = Lower(core);
        if (lw.size() > 2 && lw.compare(lw.size() - 2, 2, "'s") == 0) lw.resize(lw.size() - 2);
        if (core == "X") { sentenceStart = ends; continue; }  // a fill-in
        if (numbers.count(lw)) return LineReject::HasNumber;
        if (spec.placeOnlyViaFill && levelWords.count(lw)) return LineReject::Contradiction;  // {where} carries the place
        const bool capital = std::isupper(static_cast<unsigned char>(core[0]));
        if (capital && self.count(lw)) return LineReject::RoleSlip;
        if (capital && !ok.count(lw)) {
            if (names.tokens.count(lw)) return LineReject::UnknownName;  // a real person, not via a fill-in
            if (!sentenceStart) return LineReject::UnknownName;           // an invented proper noun
            if (!spec.knowsRen && (lw == "ren" || lw == "vale")) return LineReject::UnknownName;
        }
        if (!spec.knowsRen && (lw == "ren" || lw == "vale")) return LineReject::UnknownName;
        sentenceStart = ends;
    }
    if (words > spec.maxWords) return LineReject::TooLong;
    if (sentences > 2) return LineReject::TooManySentences;
    const auto last = line.find_last_not_of(" \t\"')");
    if (last == std::string::npos || std::string(".!?").find(line[last]) == std::string::npos) return LineReject::NoEnding;
    if (!FitsStance(spec, line)) return LineReject::WrongStance;
    return LineReject::None;
}

std::string RenderLine(const std::string& line, const std::map<std::string, std::string>& fills) {
    std::string out = line;
    for (const auto& [k, v] : fills)
        for (size_t p = out.find(k); p != std::string::npos; p = out.find(k, p + v.size())) out.replace(p, k.size(), v);
    bool start = true;  // capitalise where a sentence starts, since a fill-in may open one
    for (size_t i = 0; i < out.size(); ++i) {
        const unsigned char ch = out[i];
        if (std::isalpha(ch)) {
            if (start) out[i] = char(std::toupper(ch));
            start = false;
        } else if (ch == '.' || ch == '!' || ch == '?') start = true;
        else if (!std::isspace(ch) && ch != '"' && ch != '\'') start = false;
    }
    return out;
}

std::vector<std::string> StillValid(const SpeakerCard& c, const LineSpec& now, const std::vector<std::string>& cached,
                                    const NameIndex& names) {
    std::vector<std::string> out;
    for (const auto& l : cached)
        if (CheckLine(c, now, l, names) == LineReject::None) out.push_back(l);
    return out;
}

} // namespace morpheus
