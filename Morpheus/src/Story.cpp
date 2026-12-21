// Morpheus Story: each contract as a branching story built on a core theme. See Story.h and VOICE.md.
// Unity-build safe: helpers live in story_detail.
#include "morpheus/Story.h"

#include "Systems.h"

#include "morpheus/Wards.h"

#include <algorithm>
#include <cstdio>
#include <map>

namespace morpheus {
namespace story_detail {

Theme ThemeOf(const World& w, const Bounty& b) {
    if (b.type == BountyType::SkipTrace) return Theme::Debt;
    if (b.type == BountyType::Succession) return Theme::Ambition;
    const EventId rootId = b.thread != kNone ? b.thread : b.origin;
    const WorldEvent* root = (rootId >= 0 && rootId < EventId(w.events.size())) ? &w.events[rootId] : nullptr;
    switch (root ? root->kind : EventKind::Genesis) {
    case EventKind::PurifierFailed:
    case EventKind::Shortage:
    case EventKind::Unrest: return Theme::Survival;
    case EventKind::Hoarding: return Theme::Greed;
    case EventKind::Theft: {
        // Stealing to get by, or stealing to get ahead: it depends on whether the mark's level is going short.
        const Persona* m = w.P(b.mark);
        if (m)
            for (int g = 0; g < kGoods; ++g)
                if (w.districts[int(m->district)].shortage[g]) return Theme::Survival;
        return Theme::Greed;
    }
    case EventKind::DebtDefault: return Theme::Debt;
    case EventKind::Murder:
    case EventKind::Assault:
    case EventKind::SwornVengeance: return Theme::Revenge;
    case EventKind::FactionFormed:
    case EventKind::FactionJoined:
    case EventKind::FactionFractured:
    case EventKind::TerritoryDispute:
    case EventKind::Sabotage: return Theme::Loyalty;
    case EventKind::Leaderless:
    case EventKind::SuccessionDispute:
    case EventKind::LeaderChosen: return Theme::Ambition;
    default: return Theme::Justice;
    }
}

/** Why the mark did it, in the mark's own words, by theme. */
const char* MarkMotive(Theme t) {
    switch (t) {
    case Theme::Survival: return "My people were going without.";
    case Theme::Debt: return "The Ledger bled me dry.";
    case Theme::Greed: return "I took what I could while I could.";
    case Theme::Revenge: return "I had my reasons, and they had it coming.";
    case Theme::Loyalty: return "I did it for my own people.";
    case Theme::Ambition: return "Somebody had to take charge.";
    default: return "I didn't have a choice.";
    }
}

/** The requester's stake, in their own words, by theme. */
const char* RequesterStake(Theme t) {
    switch (t) {
    case Theme::Survival: return "We're going without down here, and {mark} made it worse.";
    case Theme::Debt: return "{mark} owes, and the rest of us still pay.";
    case Theme::Greed: return "{mark} got fat while we went hungry.";
    case Theme::Revenge: return "{mark} hurt one of mine.";
    case Theme::Loyalty: return "{mark} turned on their own.";
    case Theme::Ambition: return "{mark} wants a seat that isn't theirs.";
    default: return "{mark} broke the law, and somebody has to answer for it.";
    }
}

/** What the street says about a simmering story, by theme. Templated: the model never writes gossip. */
std::string GossipLine(Theme t) {
    switch (t) {
    case Theme::Survival: return "Heard {mark} took food when the stalls ran dry.";
    case Theme::Debt: return "Heard {mark} skipped out on the Ledger.";
    case Theme::Greed: return "Heard {mark}'s been skimming while the rest of us go short.";
    case Theme::Revenge: return "Heard {mark} settled a score. Somebody's paying for it now.";
    case Theme::Loyalty: return "Heard {mark} picked a side. The wrong one, they say.";
    case Theme::Ambition: return "Heard {mark} wants to run things. Not everyone agrees.";
    default: return "Heard there's a Ledger price on {mark}.";
    }
}

/** Someone Ren has dealt with: promoted out of the crowd, or met since. */
bool KnowsRen(const World& w, PersonaId id) {
    const Persona* p = w.P(id);
    return p && (p->promoted || p->lastRenContactShift > -100000);
}

/** Where a lead points, as a fill-in: the ward ("the lower market in Ward 2 Northeast"), else the level. */
std::string WherePhrase(const World& w, const Lead& lead) {
    const Ward* wd = w.W(lead.ward);
    return wd ? WardPhrase(*wd) : PlacePhrase(lead.where);
}

struct ArcBuilder {
    const Simulation& sim;
    const World& w;
    StoryArc& arc;
    const Bounty& b;
    const Persona& mark;
    StoryCast* cast = nullptr;

    /** Give this NPC a part, if the active stories have room under story_cast_max (or they already hold one). */
    bool Join(PersonaId id, bool force = false) {
        if (!cast) return true;
        const Persona* p = w.P(id);
        if (!p) return false;
        if (cast->Holds(id)) return true;
        if (!force && int(cast->Total()) >= w.tuning.story_cast_max) return false;
        cast->cast[p->district].insert(id);
        return true;
    }

    int Add(Beat beat, Role role, PersonaId speaker, const std::string& kind, const std::string& stance) {
        StoryNode n;
        n.id = int(arc.nodes.size());
        n.beat = beat;
        n.role = role;
        n.speaker = speaker;
        n.stance = stance;
        n.line.kind = kind;
        n.line.stance = stance;
        n.line.templated = IsTemplatedKind(kind);
        // The premise as this speaker can say it: the mark is "you", the mark's people say {victim}.
        std::string premise = arc.premise;
        const std::string who = role == Role::Mark ? "the speaker" : role == Role::Kin ? "{victim}" : "{mark}";
        for (size_t p = premise.find("{mark}"); p != std::string::npos; p = premise.find("{mark}", p + who.size()))
            premise.replace(p, 6, who);
        // The theme shapes the facts and intents (MarkMotive, RequesterStake); it is never stated in the
        // prompt, because a small model repeats it as a slogan ("the law doesn't care about the poor").
        n.line.situation = premise;
        arc.nodes.push_back(n);
        return n.id;
    }
    LineSpec& L(int node) { return arc.nodes[node].line; }
    void Fill(int node, const std::string& key, const std::string& value, bool required) {
        LineSpec& s = L(node);
        s.fills[key] = value;
        if (key == "{mark}" || key == "{victim}") s.fillPronouns[key] = PronounsFor(value);
        s.allowed.insert(key);
        if (required) s.required.insert(key);
    }
    void Link(int node, const std::string& label, Activity a, int next) {
        Branch br;
        br.label = label;
        br.activity = a;
        br.next = next;
        arc.nodes[node].branches.push_back(br);
    }
};

bool Speakable(const World& w, PersonaId id) {
    const Persona* p = w.P(id);
    return p && p->AtLarge() && !p->protectedCanon;
}

std::string Money(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "\xE2\x82\xA1%.0f", v);  // the ₡ sign: amounts are rendered, never written by the model
    return buf;
}

} // namespace story_detail

using namespace story_detail;

const char* ToString(Theme t) {
    static const char* n[] = {"survival", "debt", "greed", "revenge", "loyalty", "ambition", "justice"};
    return n[int(t)];
}
const char* ToString(Beat b) {
    static const char* n[] = {"hook", "search", "confront", "resolution", "aftermath"};
    return n[int(b)];
}
const char* ToString(Role r) {
    static const char* n[] = {"requester", "witness", "mark", "kin"};
    return n[int(r)];
}
const char* ToString(Activity a) {
    static const char* n[] = {"accept", "decline", "track", "question", "fetch", "capture", "kill", "take_bribe", "refuse", "leave"};
    return n[int(a)];
}
const char* ThemeQuestion(Theme t) {
    switch (t) {
    case Theme::Survival: return "what people do when there isn't enough";
    case Theme::Debt: return "what a debt takes from a person";
    case Theme::Greed: return "who profits when others go without";
    case Theme::Revenge: return "whether a wrong should be paid back";
    case Theme::Loyalty: return "who you stand with";
    case Theme::Ambition: return "who gets to rule";
    default: return "whether the law is fair to the poor";
    }
}

bool StoryCast::Holds(PersonaId id) const {
    for (const auto& [d, ids] : cast)
        if (ids.count(id)) return true;
    return false;
}

size_t StoryCast::Count(District d) const {
    const auto it = cast.find(d);
    return it == cast.end() ? 0 : it->second.size();
}

size_t StoryCast::Total() const {
    size_t n = 0;
    for (const auto& [d, ids] : cast) n += ids.size();
    return n;
}

StoryArc BuildArc(const Simulation& sim, BountyId id, StoryCast* cast) {
    const World& w = sim.GetWorld();
    StoryArc arc;
    if (id < 0 || id >= BountyId(w.bounties.size())) return arc;
    const Bounty& b = w.bounties[id];
    const Persona& mark = w.personas[b.mark];
    arc.bounty = id;
    arc.thread = b.thread;
    arc.theme = ThemeOf(w, b);
    const std::string offence = b.offence.empty() ? std::string("a crime") : b.offence;
    arc.premise = "There is a Ledger contract on {mark} for " + offence + ".";
    ArcBuilder A{sim, w, arc, b, mark, cast};
    A.Join(b.mark, true);  // the mark is the story: always in it
    if (cast) ++cast->arcs[mark.district];

    // --- Hook: the requester asks (only when a person, not the Ledger, posted it) ------------------
    int hook = -1;
    const PersonaId requester = b.requesterPersona;
    const bool hasRequester = requester != b.mark && Speakable(w, requester) && A.Join(requester);
    if (hasRequester && b.state == BountyState::Posted) {  // an accepted contract starts at the search
        hook = A.Add(Beat::Hook, Role::Requester, requester, "hook", "asks");
        LineSpec& s = A.L(hook);
        s.intent = "Ask the hunter to take the contract on {mark}. Your reason is in FACTS; add nothing to it.";
        s.facts = {"I put the contract on {mark}.", RequesterStake(arc.theme)};
        const Persona& r = w.personas[requester];
        for (const Memory& m : r.memories)
            if (m.subject == b.mark && (m.kind == MemoryKind::WasRobbed || m.kind == MemoryKind::WasAssaulted)) {
                s.facts.push_back(m.kind == MemoryKind::WasRobbed ? "{mark} robbed me." : "{mark} attacked me.");
                break;
            }
        A.Fill(hook, "{mark}", mark.name, true);
        s.maxWords = 22;
    }

    // --- Search: witnesses from the same leads the UI shows ---------------------------------------
    std::vector<int> witnesses, followOns;
    std::set<PersonaId> seen = {b.mark, requester};
    std::map<int, Lead> nodeLead;  // the lead behind each witness node (and its follow-on)
    std::vector<Lead> leads = sim.Leads(id);
    // People Ren already knows take the parts first (STREAMING.md 4.2): the docker he shoved is the witness.
    std::stable_partition(leads.begin(), leads.end(), [&](const Lead& l) { return KnowsRen(w, l.witness); });
    for (const Lead& lead : leads) {
        if (int(witnesses.size()) >= w.tuning.story_witnesses_max) break;
        if (seen.count(lead.witness) || !Speakable(w, lead.witness) || !A.Join(lead.witness)) continue;
        seen.insert(lead.witness);
        const Persona& p = w.personas[lead.witness];
        const DistrictState& home = w.districts[int(p.district)];
        // What this witness's level is short of, or failing that, what costs most there against its usual price.
        int shortGood = -1;
        double dearest = 0.0;
        for (int g = 0; g < kGoods; ++g) {
            const double ratio = home.shortage[g] ? 1e9 : home.price[g] / std::max(0.01, home.basePrice[g]);
            if (ratio > dearest) { dearest = ratio; shortGood = g; }
        }
        if (dearest < 1.0 + w.tuning.trade_min_margin) shortGood = -1;  // nothing is dear enough to bargain over
        std::string stance;
        const auto tie = p.ties.find(b.mark);
        if (tie != p.ties.end() && (tie->second.kind == TieKind::Family || tie->second.affinity > 0.3f)) stance = "refuses";
        else if (p.traits.greed > 0.65f && shortGood >= 0) stance = "trade";
        else if (lead.ageShifts > w.tuning.shifts_per_day * 2) stance = "stale";
        else if (lead.fidelity < 0.5f) stance = "unsure";
        else stance = "tells";
        const int n = A.Add(Beat::Search, Role::Witness, lead.witness, "witness." + stance, stance);
        LineSpec& s = A.L(n);
        s.listener = Listener::Ren;
        s.maxWords = 18;
        s.placeOnlyViaFill = true;
        A.Fill(n, "{mark}", mark.name, stance == "refuses");
        if (stance == "refuses") {
            s.intent = "Refuse to tell the hunter anything about {mark}, and make it clear you protect {mark}.";
            s.facts = {tie->second.kind == TieKind::Family ? "{mark} is family." : "{mark} is a friend of mine."};
        } else if (stance == "trade") {
            s.intent = "Say you'll tell the hunter where {mark} went if the hunter brings your level some {good}. Don't give the place yet.";
            s.facts = {"I know where {mark} went.", home.shortage[shortGood] ? "We're short of {good} down here." : "{good} costs too much down here."};
            A.Fill(n, "{good}", ToString(Good(shortGood)), true);
        } else {
            A.Fill(n, "{where}", WherePhrase(w, lead), true);
            if (stance == "tells") {
                s.intent = "Tell the hunter where you saw {mark}: {where}. Sound sure.";
                s.facts = {"I saw {mark} at {where}."};
            } else if (stance == "unsure") {
                s.intent = "Tell the hunter you might have seen {mark} at {where}, but you're not sure.";
                s.facts = {"I think I saw {mark} at {where}, but the light was bad."};
            } else {
                s.intent = "Tell the hunter {mark} was at {where}, but that was days ago.";
                s.facts = {"I saw {mark} at {where}, days back."};
            }
        }
        witnesses.push_back(n);
        nodeLead[n] = lead;
        // A trade becomes a lead once Ren brings the goods.
        if (stance == "trade") {
            const int after = A.Add(Beat::Search, Role::Witness, lead.witness, "witness.tells", "tells");
            LineSpec& t = A.L(after);
            t.maxWords = 18;
            t.placeOnlyViaFill = true;
            t.intent = "The hunter brought the {good}. Keep your word: tell the hunter {mark} went to {where}.";
            t.facts = {"I saw {mark} at {where}.", "You brought the {good}, so here it is."};
            A.Fill(after, "{mark}", mark.name, false);
            A.Fill(after, "{where}", WherePhrase(w, lead), true);
            A.Fill(after, "{good}", ToString(Good(shortGood)), false);
            Branch fetch;
            fetch.label = std::string("Bring ") + ToString(Good(shortGood));
            fetch.activity = Activity::Fetch;
            fetch.good = Good(shortGood);
            fetch.where = p.district;
            fetch.next = after;
            fetch.cost = sim.FetchCost(Good(shortGood));
            arc.nodes[n].branches.push_back(fetch);
            followOns.push_back(after);
            nodeLead[after] = lead;
        }
    }

    // --- Confront: the mark -------------------------------------------------------------------------
    const int spotted = A.Add(Beat::Confront, Role::Mark, b.mark, "mark.spotted", "runs");
    {
        LineSpec& s = A.L(spotted);
        s.listener = Listener::Crowd;
        s.intent = "Panic and run: a shout, no threats, no explanations.";
        s.facts = {"There's a Ledger contract on me."};
        s.maxWords = 10;
    }
    std::string cornerStance = "bitter";
    if (mark.traits.boldness > 0.6f) cornerStance = "defiant";
    else if (mark.traits.empathy > 0.6f || mark.traits.boldness < 0.4f) cornerStance = "begs";
    const int cornered = A.Add(Beat::Confront, Role::Mark, b.mark, "mark.cornered", cornerStance);
    {
        LineSpec& s = A.L(cornered);
        s.intent = cornerStance == "defiant" ? "Stand your ground and spit one bitter line at the hunter. No threats you can't back."
                   : cornerStance == "begs" ? "Beg the hunter to let you go, and say why it matters."
                                            : "Give up with one bitter line about why you did it.";
        s.facts = {"They want me for {offence}.", MarkMotive(arc.theme)};
        for (const auto& [other, tie] : mark.ties)
            if (tie.kind == TieKind::Family && w.P(other) && w.P(other)->AtLarge()) { s.facts.push_back("My family needs me."); break; }
        A.Fill(cornered, "{offence}", offence, false);
        s.maxWords = 16;
    }
    int bargain = -1;
    if (b.bribe > 0.0) {
        bargain = A.Add(Beat::Confront, Role::Mark, b.mark, "mark.bargain", "offers");
        LineSpec& s = A.L(bargain);
        s.intent = "Offer the hunter {bribe} to let you go. Make it sound like everything you have.";
        s.facts = {"I can pay {bribe}.", "The Ledger never needs to know."};
        A.Fill(bargain, "{bribe}", Money(b.bribe), true);
        s.maxWords = 18;
    }

    // --- Resolution and aftermath -------------------------------------------------------------------
    const int captured = A.Add(Beat::Resolution, Role::Mark, b.mark, "mark.captured", "resigned");
    A.L(captured).intent = "The hunter is walking you to the lift. One last word: resigned or bitter.";
    A.L(captured).facts = {"It's over. The Ledger has me."};
    A.L(captured).maxWords = 14;
    int released = -1;
    if (bargain >= 0) {
        released = A.Add(Beat::Resolution, Role::Mark, b.mark, "mark.released", "relieved");
        A.L(released).intent = "You paid and the hunter is letting you go. Slip away with one line: thanks, or a warning to keep quiet.";
        A.L(released).facts = {"I paid and I'm free."};
        A.L(released).maxWords = 12;
    }
    int reqCaptured = -1, reqKilled = -1, reqReleased = -1;
    if (hasRequester) {
        const Persona& r = w.personas[requester];
        reqCaptured = A.Add(Beat::Aftermath, Role::Requester, requester, "requester.captured", "satisfied");
        A.L(reqCaptured).intent = "React to {mark} being brought in alive: relief or grim satisfaction.";
        A.Fill(reqCaptured, "{mark}", mark.name, false);
        reqKilled = A.Add(Beat::Aftermath, Role::Requester, requester, "requester.killed", r.traits.empathy > 0.6f ? "shaken" : "cold");
        A.L(reqKilled).intent = r.traits.empathy > 0.6f ? "{mark} is dead. You wanted them to answer for it, not die. Say so."
                                                        : "{mark} is dead. Show cold approval.";
        A.Fill(reqKilled, "{mark}", mark.name, false);
        if (bargain >= 0) {
            reqReleased = A.Add(Beat::Aftermath, Role::Requester, requester, "requester.released", "furious");
            A.L(reqReleased).intent = "You found out the hunter let {mark} walk for money. Be angry.";
            A.Fill(reqReleased, "{mark}", mark.name, false);
        }
        for (int n : {reqCaptured, reqKilled, reqReleased})
            if (n >= 0) { A.L(n).facts = {"I put the contract on {mark}."}; A.L(n).maxWords = 16; }
        // What happened, so the reaction is about the outcome and not a guess.
        A.L(reqCaptured).facts.push_back("The hunter brought {mark} in alive.");
        A.L(reqKilled).facts.push_back("{mark} is dead. The hunter killed them.");
        if (reqReleased >= 0) A.L(reqReleased).facts.push_back("The hunter let {mark} go for money.");
    }
    // The mark's closest person: the one who carries what Ren did next.
    PersonaId kin = kNone;
    float best = 0.5f;
    for (const auto& [other, tie] : mark.ties) {
        if (other == requester || !Speakable(w, other)) continue;
        const float score = tie.kind == TieKind::Family ? 1.0f + tie.affinity : tie.affinity;
        if (score > best) { best = score; kin = other; }
    }
    if (kin != kNone && !A.Join(kin)) kin = kNone;
    int kinKilled = -1, kinCaptured = -1;
    if (kin != kNone) {
        const bool family = mark.ties.at(kin).kind == TieKind::Family;
        kinKilled = A.Add(Beat::Aftermath, Role::Kin, kin, "kin.killed", "vengeful");
        A.L(kinKilled).intent = "The hunter killed {victim}. Make him feel it, and say what {victim} was to you.";
        kinCaptured = A.Add(Beat::Aftermath, Role::Kin, kin, "kin.captured", "grieving");
        A.L(kinCaptured).intent = "The hunter took {victim} to the Ledger. Curse him or beg for {victim}.";
        for (int n : {kinKilled, kinCaptured}) {
            A.Fill(n, "{victim}", mark.name, true);
            A.L(n).facts = {family ? "{victim} is family." : "{victim} is my friend."};
            A.L(n).maxWords = 16;
        }
    }

    // --- Branches ----------------------------------------------------------------------------------
    const int firstSearch = witnesses.empty() ? spotted : witnesses.front();
    if (hook >= 0) {
        A.Link(hook, "Take the contract", Activity::Accept, firstSearch);
        A.Link(hook, "Not my problem", Activity::Decline, -1);
    }
    // Where a lead sends Ren. A true lead (fresh or stale) finds the mark; a wrong one finds a local who
    // hasn't seen them, and the hunt goes back to the next witness, or ends for now.
    auto trackFrom = [&](int n, int fallback) {
        const Lead& lead = nodeLead.at(n);
        Branch track;
        track.label = "Head to " + WherePhrase(w, lead);
        track.activity = Activity::Track;
        track.where = lead.where;
        track.ward = lead.ward;
        track.next = spotted;
        if (lead.wrong) {
            track.coldTrail = true;
            track.next = fallback;
            // A local of the ward the lead names: someone Ren knows if there is one, else anyone in that ward,
            // else anyone on that level.
            PersonaId local = kNone;
            for (int pass = 0; pass < 3 && local == kNone; ++pass)
                for (const Persona& p : w.personas) {
                    if (p.district != lead.where || seen.count(p.id) || !Speakable(w, p.id)) continue;
                    if (pass < 2 && lead.ward != kNone && p.ward != lead.ward) continue;
                    if (pass == 0 && !KnowsRen(w, p.id)) continue;
                    if (A.Join(p.id)) { local = p.id; break; }
                }
            if (local != kNone) {
                seen.insert(local);
                const int cold = A.Add(Beat::Search, Role::Witness, local, "witness.cold", "cold");
                LineSpec& c = A.L(cold);
                c.intent = "Tell the hunter you haven't seen {mark} around here.";
                c.facts = {"I haven't seen {mark} here."};
                c.maxWords = 14;
                c.placeOnlyViaFill = true;
                A.Fill(cold, "{mark}", mark.name, true);
                if (fallback >= 0) A.Link(cold, "Ask someone else", Activity::Question, fallback);
                else A.Link(cold, "Drop it for now", Activity::Leave, -1);
                track.next = cold;
            }
        }
        arc.nodes[n].branches.push_back(track);
    };
    for (size_t i = 0; i < witnesses.size(); ++i) {
        const int n = witnesses[i];
        const int nextWitness = i + 1 < witnesses.size() ? witnesses[i + 1] : -1;
        if (arc.nodes[n].line.fills.count("{where}")) trackFrom(n, nextWitness);
        // The last witness hands Ren nothing for free: no more leads means the hunt stops for now.
        if (nextWitness >= 0) A.Link(n, "Ask someone else", Activity::Question, nextWitness);
        else A.Link(n, "Drop it for now", Activity::Leave, -1);
    }
    for (size_t i = 0; i < followOns.size(); ++i) {
        // After a fetch the witness keeps their word, but what they believe may still be wrong.
        int nextWitness = -1;
        for (size_t j = 0; j + 1 < witnesses.size(); ++j)
            if (nodeLead.at(witnesses[j]).witness == nodeLead.at(followOns[i]).witness) nextWitness = witnesses[j + 1];
        trackFrom(followOns[i], nextWitness);
    }
    A.Link(spotted, "Give chase", Activity::Track, cornered);
    auto endings = [&](int from, const std::string& prefix) {
        Branch cap;
        cap.label = prefix + "Bring them in alive";
        cap.activity = Activity::Capture;
        cap.outcome = Outcome::CapturedAlive;
        cap.next = captured;
        arc.nodes[from].branches.push_back(cap);
        if (!b.aliveOnly) {
            Branch kill;
            kill.label = prefix + "Kill them";
            kill.activity = Activity::Kill;
            kill.outcome = Outcome::Killed;
            kill.next = kinKilled >= 0 ? kinKilled : reqKilled;
            arc.nodes[from].branches.push_back(kill);
        }
    };
    endings(cornered, "");
    if (bargain >= 0) {
        A.Link(cornered, "Hear them out", Activity::Question, bargain);
        Branch take;
        take.label = "Take the money";
        take.activity = Activity::TakeBribe;
        take.outcome = Outcome::ReleasedForBribe;
        take.next = released;
        arc.nodes[bargain].branches.push_back(take);
        endings(bargain, "No deal: ");  // one offer only: no going back to hear it again
        A.Link(released, "Let them go", Activity::Leave, reqReleased);
    }
    A.Link(captured, "Hand them to the Ledger", Activity::Leave, kinCaptured >= 0 ? kinCaptured : reqCaptured);
    if (kinCaptured >= 0) A.Link(kinCaptured, "Walk on", Activity::Leave, reqCaptured);
    if (kinKilled >= 0) A.Link(kinKilled, "Walk on", Activity::Leave, reqKilled);
    for (int n : {reqCaptured, reqKilled, reqReleased})
        if (n >= 0) A.Link(n, "Leave", Activity::Leave, -1);

    arc.entry = hook >= 0 ? hook : firstSearch;  // accepted contracts have no hook
    for (StoryNode& n : arc.nodes) {
        if (n.line.listener == Listener::Ren) n.line.knowsRen = true;
        Fingerprint(n.line, n.speaker);
    }
    return arc;
}

std::vector<StoryArc> ArcsToVoice(const Simulation& sim, int unlockedLevels, size_t maxPosted, StoryCast* castOut) {
    const World& w = sim.GetWorld();
    StoryCast local;
    StoryCast& cast = castOut ? *castOut : local;
    std::vector<StoryArc> out;
    for (const Bounty& b : w.bounties)
        if (b.state == BountyState::Accepted) out.push_back(BuildArc(sim, b.id, &cast));  // the one Ren is on: always
    // The other slots (mid and high tiers): the next stories, chosen the same way skeletons are ranked.
    size_t posted = 0;
    for (const StorySkeleton& k : Skeletons(sim, unlockedLevels)) {
        if (int(out.size()) >= w.tuning.story_active_max || posted >= maxPosted) break;
        if (!cast.Holds(k.mark) && int(cast.Total()) >= w.tuning.story_cast_max) break;
        out.push_back(BuildArc(sim, k.bounty, &cast));
        ++posted;
    }
    return out;
}

std::vector<StorySkeleton> Skeletons(const Simulation& sim, int unlockedLevels) {
    const World& w = sim.GetWorld();
    std::vector<StorySkeleton> out;
    int rank = 0;
    for (const Bounty* b : sim.Board(unlockedLevels)) {
        if (b->state != BountyState::Posted) continue;
        StorySkeleton k;
        k.bounty = b->id;
        k.theme = ThemeOf(w, *b);
        k.mark = b->mark;
        k.requester = b->requesterPersona != b->mark ? b->requesterPersona : kNone;
        const Persona& m = w.personas[b->mark];
        k.ward = m.ward;
        k.premise = "There is a Ledger contract on {mark} for " + (b->offence.empty() ? std::string("a crime") : b->offence) + ".";
        k.rumour = GossipLine(k.theme);
        // Who's in it: the requester, the mark's close people, and whoever saw the mark.
        std::set<PersonaId> involved;
        if (k.requester != kNone) involved.insert(k.requester);
        for (const auto& [other, tie] : m.ties)
            if (tie.affinity > 0.5f && w.P(other) && w.P(other)->AtLarge()) involved.insert(other);
        for (const Lead& l : sim.Leads(b->id)) involved.insert(l.witness);
        involved.erase(b->mark);
        k.involved.assign(involved.begin(), involved.end());
        for (PersonaId id : k.involved) k.knownToRen += KnowsRen(w, id);
        k.knownToRen += KnowsRen(w, b->mark);
        // Next-story score (STREAMING.md 5.2): people Ren knows first, then the director's own order.
        k.score = 2.0 * k.knownToRen + 1.0 / (1.0 + rank++);
        out.push_back(k);
    }
    std::stable_sort(out.begin(), out.end(), [](const StorySkeleton& a, const StorySkeleton& b) { return a.score > b.score; });
    return out;
}

std::vector<LineSpec> GossipBarks(const Simulation& sim, WardId ward, int unlockedLevels, size_t max) {
    std::vector<LineSpec> out;
    const World& w = sim.GetWorld();
    const Ward* here = w.W(ward);
    if (!here || !w.tuning.gossip_from_skeletons) return out;
    // Stories simmering in this ward first, then its neighbours, then the rest of its level.
    auto distance = [&](WardId other) {
        if (other == ward) return 0;
        for (WardId n : here->neighbours)
            if (n == other) return 1;
        const Ward* o = w.W(other);
        return o && o->level == here->level ? 2 : 9;
    };
    std::vector<std::pair<int, const StorySkeleton*>> near;
    const std::vector<StorySkeleton> all = Skeletons(sim, unlockedLevels);
    for (const StorySkeleton& k : all)
        if (distance(k.ward) <= 2) near.push_back({distance(k.ward), &k});
    std::stable_sort(near.begin(), near.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [d, k] : near) {
        if (out.size() >= max) break;
        LineSpec s;
        s.kind = "bark.gossip";
        s.stance = ToString(k->theme);
        s.listener = Listener::Neighbour;
        s.knowsRen = false;
        s.templated = true;  // from the skeleton's rumour, never the model (STREAMING.md 5.2)
        s.situation = "Talk on the street about someone in trouble with the Ledger.";
        s.intent = "Pass on the rumour.";
        s.facts = {k->rumour};
        s.fills["{mark}"] = w.personas[k->mark].name;
        s.fillPronouns["{mark}"] = PronounsFor(w.personas[k->mark].name);
        s.allowed.insert("{mark}");
        s.required.insert("{mark}");
        s.maxWords = 14;
        Fingerprint(s, kNone);
        out.push_back(s);
    }
    return out;
}

std::vector<PersonaId> CrowdVoices(const Simulation& sim, int unlockedLevels, const StoryCast& cast) {
    const World& w = sim.GetWorld();
    std::map<District, std::vector<std::pair<int, PersonaId>>> byLevel;
    for (const Persona& p : w.personas)
        if (p.AtLarge() && !p.protectedCanon && int(p.district) < unlockedLevels && !cast.Holds(p.id))
            byLevel[p.district].push_back({-sim.OpinionOfRen(p.id).rumoursHeard, p.id});
    std::vector<PersonaId> out;
    for (auto& [level, people] : byLevel) {
        std::sort(people.begin(), people.end());
        for (size_t i = 0; i < people.size() && int(i) < w.tuning.crowd_voices_per_level; ++i) out.push_back(people[i].second);
    }
    return out;
}

BranchResult ApplyBranch(Simulation& sim, const StoryArc& arc, int nodeId, int branch) {
    BranchResult r;
    const StoryNode* node = nullptr;
    for (const StoryNode& n : arc.nodes)
        if (n.id == nodeId) node = &n;
    if (!node || branch < 0 || branch >= int(node->branches.size())) { r.error = "no such choice"; return r; }
    const Branch& br = node->branches[branch];
    switch (br.activity) {
    case Activity::Accept: {
        std::string err;
        r.ok = sim.Accept(arc.bounty, &err);
        r.error = err;
        if (r.ok) r.next = br.next;
        return r;
    }
    case Activity::Capture:
    case Activity::Kill:
    case Activity::TakeBribe: {
        ResolveContext ctx;
        ctx.witnessed = true;
        r.resolve = sim.Resolve(arc.bounty, br.outcome, ctx);
        r.ok = r.resolve.ok;
        r.error = r.resolve.error;
        if (r.ok) r.next = br.next;
        return r;
    }
    case Activity::Fetch:
        r.delivered = sim.DeliverGoods(br.where, br.good);
        r.ok = r.delivered > 0.0;
        if (r.ok) r.next = br.next;
        return r;
    default:
        r.ok = true;  // Track, Question, Decline, Refuse, Leave: the story moves, the world doesn't
        r.next = br.next;
        return r;
    }
}

} // namespace morpheus
