#pragma once
// Morpheus Voice: what the model is asked to write, and the checks a written line must pass.
// The simulation decides; the model only phrases. Nothing here calls a model: a backend (llama.cpp in the
// test harness, a UE subsystem later) takes VoicePrompt in and hands raw text back to ParseLines/CheckLine.
// See VOICE.md.
#include "morpheus/Simulation.h"

#include <set>
#include <string>
#include <vector>

namespace morpheus {

/** Bark slots (VOICE.md section 3). Conversation sequences come later, as trees built by the sim. */
enum class VoiceSlot : uint8_t {
    Idle, SpotsRen, RecognisesRen, Flees, Cornered, Bargaining, Ambush, Witness, Count
};

struct SlotSpec {
    VoiceSlot slot = VoiceSlot::Idle;
    const char* name = "";
    const char* when = "";          // the moment, told to the model
    int variants = 2;
    int maxWords = 14;
    const char* placeholders = "";  // fill-ins the line may use, e.g. "{bribe}"
};
const SlotSpec& Spec(VoiceSlot s);
const char* ToString(VoiceSlot s);

enum class BeliefKind : uint8_t { Contract, Sighting, AboutRen, Hoarding, Memory, Level, Tie };

/** Everything the model may know about one persona: who they are and what THEY believe (wrong rumours
 *  included). The same card goes to every model; only the backend's chat template differs. */
struct PersonaCard {
    PersonaId id = kNone;
    std::string name, job, level, faction, factionRole;
    std::string pronouns;             // "he/him", "she/her", "they/them": the model never guesses
    int age = 30;
    std::vector<std::string> temperament;
    std::string mood;
    std::string viewOfRen;            // built from rumours heard and memories, never from the truth
    std::vector<std::string> believes;  // short facts as this persona holds them, most important first
    std::vector<BeliefKind> beliefKinds;  // parallel to believes; each slot uses only some kinds
    std::vector<std::string> allowedNames;  // proper names a line may use
    std::vector<std::string> doesNotKnow;   // true facts this persona lacks; a line naming one is a leak
    std::string witnessOf;            // the mark this persona thinks they saw (Witness slot)
    std::string witnessWhere;         // where they think they saw them
    std::string witnessOfPronouns;
    double bribe = 0.0;               // what they offer if cornered (Bargaining fills {bribe})
    /** Hard: a change can make an old line false, so it is dropped. Soft: tone only, rewrite when idle. */
    uint64_t hardFingerprint = 0, softFingerprint = 0;

    void Tell(BeliefKind k, const std::string& fact) { believes.push_back(fact); beliefKinds.push_back(k); }
};

PersonaCard BuildCard(const Simulation& sim, PersonaId id);

/** Ren Vale's card. Ren is fixed (L0): authored here, never generated or changed by the simulation.
 *  publicFacts is what anyone in Mirethe could know or see, and is the only part that goes into a crowd
 *  persona's prompt. privateFacts is Ren's own story, kept for Ren's lines and for the writers, and never
 *  sent with an NPC prompt, so no stranger can know it. */
struct HeroCard {
    std::string name = "Ren Vale";
    std::string pronouns = "he/him";
    std::string role;
    std::vector<std::string> publicFacts;
    std::vector<std::string> privateFacts;
};
const HeroCard& RenCard();
/** Pronouns for a crowd persona: fixed per persona and derived from their name, so the world is unchanged. */
std::string PronounsFor(const std::string& name);
/** The slots this persona needs lines for right now (a mark needs Flees, a sworn avenger Ambush...). */
std::vector<VoiceSlot> SlotsFor(const Simulation& sim, PersonaId id);
/** Who most needs lines, highest priority first (VOICE.md 6.3), ignoring presence. */
std::vector<PersonaId> VoicePriority(const Simulation& sim, size_t maxCount);

struct VoicePrompt {
    std::string system, user;
    int variants = 2;     // lines kept per slot
    int candidates = 4;   // lines asked for; the ones that pass the checks are kept
    int maxTokens = 120;
    std::string jsonSchema;  // forces {"lines":[...]} on backends that support constrained output
};
VoicePrompt BuildPrompt(const PersonaCard& card, VoiceSlot slot);
std::string CardJson(const PersonaCard& card);

/** Pulls the lines out of a {"lines":[...]} reply. Tolerates text around the object. */
std::vector<std::string> ParseLines(const std::string& reply, bool* ok = nullptr);

enum class LineReject : uint8_t {
    None, Empty, TooLong, HasDigits, UnknownName, Leak, BadPlaceholder, Meta, WrongScript, Contradiction
};
const char* ToString(LineReject r);

/** Every name in the world, so a line naming someone this persona has no reason to know is caught. */
struct NameIndex {
    std::set<std::string> tokens;  // lower-case first names and surnames of every persona
};
NameIndex BuildNameIndex(const World& w);
LineReject CheckLine(const PersonaCard& card, VoiceSlot slot, const std::string& line, const NameIndex& names);

std::string JsonEscape(const std::string& s);

} // namespace morpheus
