#pragma once
// Morpheus Story: every contract as a branching story the player chooses through.
//
// A storyline comes from the simulation (a bounty and the chain of events that caused it). It carries a
// core theme, a premise, and a fixed structure of beats:
//
//   Hook (the requester asks) -> Search (witnesses) -> Confront (the mark) -> Resolution -> Aftermath
//
// Each node is one character at one beat: their attributes (SpeakerCard), their role, a stance the sim
// chose (a witness tells, hedges, refuses, or wants something), the line they must say (LineSpec), and
// the branches open to Ren. Each branch is an activity (accept, track, question, fetch, capture, kill,
// take the bribe...) that leads to the next node and, where it changes the world, to a Simulation call.
// The model only writes the line for a node, pushing towards the branches the sim already built.
#include "morpheus/Voice.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace morpheus {

/** Core storytelling themes. Every storyline is built around one. */
enum class Theme : uint8_t { Survival, Debt, Greed, Revenge, Loyalty, Ambition, Justice, Count };
enum class Beat : uint8_t { Hook, Search, Confront, Resolution, Aftermath, Count };
enum class Role : uint8_t { Requester, Witness, Mark, Kin, Count };
enum class Activity : uint8_t { Accept, Decline, Track, Question, Fetch, Capture, Kill, TakeBribe, Refuse, Leave, Count };

const char* ToString(Theme t);
const char* ToString(Beat b);
const char* ToString(Role r);
const char* ToString(Activity a);
/** One line on what the theme is about, given to the model and to writers. */
const char* ThemeQuestion(Theme t);

struct Branch {
    std::string label;      // the player's choice, templated (never generated)
    Activity activity = Activity::Leave;
    int next = -1;          // node this leads to, -1 = leaves the story
    Outcome outcome = Outcome::CapturedAlive;  // Capture / Kill / TakeBribe
    Good good = Good::Food;                     // Fetch
    District where = District::Foundation;      // Track / Fetch
    bool coldTrail = false;  // Track: the lead was wrong; the hunt goes on without finding the mark
    double cost = 0.0;       // Fetch: what the goods cost Ren at the source level (the game charges it)
};

struct StoryNode {
    int id = 0;
    Beat beat = Beat::Hook;
    Role role = Role::Witness;
    PersonaId speaker = kNone;
    std::string stance;     // "tells", "unsure", "stale", "refuses", "trade", "defiant", "begs"...
    LineSpec line;
    std::vector<Branch> branches;
};

struct StoryArc {
    BountyId bounty = kNone;
    EventId thread = kNone;
    Theme theme = Theme::Justice;
    std::string premise;    // what this story is about, from the sim's event chain
    std::vector<StoryNode> nodes;  // nodes[i].id == i
    int entry = 0;                 // where the player meets the story: the hook, else the first witness
};

/** Who holds a part in an emergent story, by level. Capped by tuning: story_arcs_per_level stories rooted on
 *  a level (the mark's), story_cast_per_level NPCs with a part (counted on their own level). This is the knob
 *  that sets how much the engine generates: raise it for more emergent narratives. */
struct StoryCast {
    std::map<District, int> arcs;
    std::map<District, std::set<PersonaId>> cast;
    bool Holds(PersonaId id) const;
    size_t Count(District d) const;
};

/** The story of one contract. Protected cast never speak in a generated node. With a cast, every NPC who takes
 *  a part must fit under story_cast_per_level (the mark always does); witnesses, kin and locals who don't fit
 *  are left out, and a requester who doesn't fit gets no hook or aftermath. */
StoryArc BuildArc(const Simulation& sim, BountyId id, StoryCast* cast = nullptr);
/** Arcs worth voicing now: the accepted contract first (always), then the top posted ones Ren can see, while
 *  their level has room under story_arcs_per_level and story_cast_per_level. Fills `cast` if given. */
std::vector<StoryArc> ArcsToVoice(const Simulation& sim, int unlockedLevels, size_t maxPosted = 1, StoryCast* cast = nullptr);
/** People outside any story who get crowd barks: at most crowd_voices_per_level per unlocked level, those who
 *  have heard most about Ren first. Never protected cast, never anyone holding a story part. */
std::vector<PersonaId> CrowdVoices(const Simulation& sim, int unlockedLevels, const StoryCast& cast);

struct BranchResult {
    bool ok = false;
    std::string error;
    int next = -1;
    ResolveResult resolve;  // Capture / Kill / TakeBribe
    double delivered = 0;   // Fetch
};
/** What a choice does in the world. Track, Question, Decline, Refuse and Leave only move the story. */
BranchResult ApplyBranch(Simulation& sim, const StoryArc& arc, int node, int branch);

} // namespace morpheus
