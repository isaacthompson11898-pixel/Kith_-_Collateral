#pragma once
// Morpheus Voice: the lines a model is asked to write, and the checks a written line must pass.
//
// The simulation decides; the model only phrases. Every request is a LineSpec: who speaks (SpeakerCard),
// to whom (Listener), where they are in a story (situation), the facts in their own words, and the one
// direction the line must push (intent). Facts that matter to play (who, where, how much) are fill-ins
// such as {mark} and {where} that the game renders, so the model can't get them wrong.
// Story arcs (Story.h) build most LineSpecs; CrowdBarks covers people outside any storyline.
// Nothing here calls a model. See VOICE.md.
#include "morpheus/Simulation.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace morpheus {

// ---------------------------------------------------------------------------------------------
// Who speaks
// ---------------------------------------------------------------------------------------------

/** A crowd persona as a speaker: identity and voice only. Facts live on the LineSpec. */
struct SpeakerCard {
    PersonaId id = kNone;
    std::string name, pronouns, job, level, faction, factionRole;
    int age = 30;
    std::vector<std::string> habits;  // temperament as speech habits ("clipped, few words")
    std::string mood;
    bool protectedCast = false;       // named cast: authored lines only, never generated
};
SpeakerCard BuildSpeaker(const Simulation& sim, PersonaId id);

/** Ren Vale's card. Ren is fixed (L0): authored here, never generated or changed by the simulation.
 *  publicFacts is what anyone in Mirethe could know and is the only part a crowd prompt sees.
 *  privateFacts is Ren's own story, kept for Ren's lines and the writers, never sent with an NPC prompt. */
struct HeroCard {
    std::string name = "Ren Vale";
    std::string pronouns = "he/him";
    std::string role;
    std::vector<std::string> publicFacts;
    std::vector<std::string> privateFacts;
};
const HeroCard& RenCard();
/** Pronouns for a crowd persona: fixed per persona, derived from the name so the world is unchanged. */
std::string PronounsFor(const std::string& name);

// ---------------------------------------------------------------------------------------------
// What to write
// ---------------------------------------------------------------------------------------------

enum class Listener : uint8_t { Ren, Neighbour, Self, Crowd };
const char* ToString(Listener l);

struct LineSpec {
    std::string kind;          // "witness.tells", "mark.cornered", "bark.idle"... picks the approved examples
    std::string stance;        // the sim's choice for this line ("begs", "unsure"...); checked by CheckLine
    bool templated = false;    // authored lines only (TemplateLines): never sent to the model
    Listener listener = Listener::Ren;
    bool knowsRen = true;      // false: the speaker sees an unnamed hunter, and Ren's name is not allowed
    std::string situation;     // where the speaker is in the story, in plain words
    std::string intent;        // the one direction the line must push
    std::vector<std::string> facts;  // in the speaker's own words (first person), may hold fill-ins
    std::set<std::string> required;  // fill-ins every line must contain, e.g. "{where}"
    std::set<std::string> allowed;   // fill-ins a line may contain (required ones included)
    std::map<std::string, std::string> fills;  // rendered values, e.g. {where} -> "down on Foundation"
    std::map<std::string, std::string> fillPronouns;  // {mark} -> "she/her": goes in the prompt and the check
    bool placeOnlyViaFill = false;   // a level name in the line itself is a contradiction ({where} carries it)
    int maxWords = 14;
    int variants = 2;    // good lines wanted
    int candidates = 4;  // lines asked for; the ones that pass are kept
    /** Hash of exactly what this line depends on. A change means a cached line could now be false. */
    uint64_t fingerprint = 0;
};
/** Sets spec.fingerprint from kind, listener, facts, intent and fill values ({bribe} by key only:
 *  amounts are rendered at display time and never make a line stale). */
void Fingerprint(LineSpec& spec, PersonaId speaker);

/** People outside any storyline: idle talk, a hunter walking past, recognising Ren. Never a mark's
 *  contract (an overheard "they're after me" would give the mark away before the scan tells). */
std::vector<LineSpec> CrowdBarks(const Simulation& sim, PersonaId id);

struct VoicePrompt {
    std::string system, user;
    int variants = 2, candidates = 4;
    int maxTokens = 160;
    uint64_t seed = 0;
    std::string jsonSchema;
};
/** Prompt order is fixed for prefix caching: style guide and rules, then the kind's examples, then the
 *  speaker, then this line's story, facts and intent. */
VoicePrompt BuildPrompt(const SpeakerCard& speaker, const LineSpec& spec);

/** Draft approved lines per kind, used as few-shot examples. DRAFT: Isaac signs these off. */
const std::vector<std::string>& Examples(const std::string& kind);
/** Kinds the model does badly enough that they are authored only (VOICE_REVIEW_2 change 5). */
bool IsTemplatedKind(const std::string& kind);
/** Authored lines for a spec, by kind and stance, keeping only those whose fill-ins the spec has (DRAFT for
 *  Isaac). Used for templated kinds, and as the fallback when no generated line passes. */
std::vector<std::string> TemplateLines(const LineSpec& spec);
/** Does the line do what its stance says? Cheap word checks: a "begs" line pleads, a "relieved" line isn't
 *  in chains, an "unsure" one hedges. True when the stance has no check. */
bool FitsStance(const LineSpec& spec, const std::string& line);

// ---------------------------------------------------------------------------------------------
// Checking what came back
// ---------------------------------------------------------------------------------------------

/** Lines from a {"lines":[...]} reply. Never throws; drops empties and duplicates. */
std::vector<std::string> ParseLines(const std::string& reply, bool* ok = nullptr);

enum class LineReject : uint8_t {
    None, Empty, TooLong, TooManySentences, NoEnding, HasNumber, UnknownName, MissingFill, UnknownFill,
    Contradiction, RoleSlip, Cliche, WorldError, Meta, WrongScript, Copied, WrongPronoun, BadPunctuation, WrongStance
};
const char* ToString(LineReject r);

struct NameIndex {
    std::set<std::string> tokens;  // lower-case first names and surnames of every persona
};
NameIndex BuildNameIndex(const World& w);
LineReject CheckLine(const SpeakerCard& speaker, const LineSpec& spec, const std::string& line, const NameIndex& names);

/** Replaces fill-ins with their values for display. */
std::string RenderLine(const std::string& line, const std::map<std::string, std::string>& fills);
/** The runtime picker's guard: cached lines still valid against the spec as it is now. */
std::vector<std::string> StillValid(const SpeakerCard& speaker, const LineSpec& now, const std::vector<std::string>& cached,
                                    const NameIndex& names);

std::string JsonEscape(const std::string& s);
/** A level as {where} holds it: "Foundation", "the Docks". The line supplies the preposition. */
std::string PlacePhrase(District d);

} // namespace morpheus
