# Morpheus Voice: NPC dialogue through a swappable model

Status: design. The persona card, bark slots, prompts, line checks and a text test harness are built (section 14); the planner, cache and Unreal backend are not. This covers what the simulation must hand the model, what the model writes, and how the model can be swapped for a bigger one when hardware allows, with no code change.

## 0. How it's structured: a branching story, not chat

Every line belongs to a structure the simulation builds first. The model is handed one node of it and writes only the words.

```
Character (attributes)  ->  Storyline (theme)  ->  Beat  ->  Node (stance, intent)  ->  Branches (activities)
```

- **Character.** Speaker card: name, pronouns, age, job and level, and faction. Temperament is turned into speech habits ("clipped, few words", "talks about price"), and mood comes from hunger, debt, recent blows and unrest.
- **Storyline.** Each contract is a story (`Story.h`, `BuildArc`). Its **theme** comes from the event chain that caused it:

  | Theme | What the story asks |
  |---|---|
  | Survival | what people do when there isn't enough |
  | Debt | what a debt takes from a person |
  | Greed | who profits when others go without |
  | Revenge | whether a wrong should be paid back |
  | Loyalty | who you stand with |
  | Ambition | who gets to rule |
  | Justice | whether the law is fair to the poor |

- **Beats.** Every contract follows the same structure:
  1. **Hook:** the requester asks. This beat appears only on a posted contract: an accepted one starts at the search.
  2. **Search:** witnesses.
  3. **Confront:** the mark.
  4. **Resolution:** the mark after capture or release.
  5. **Aftermath:** the requester and the mark's kin react.
- **Node.** One character at one beat. It has a **stance chosen by the sim** and an **intent**, the one direction the line must push.
  - A witness *tells*, is *unsure*, is *stale*, *refuses* (the mark is a friend) or wants a *trade*. A trade only happens when something on the witness's level is short or dear. The requester is never a witness.
  - A local on a level a wrong lead points to is *cold*: they haven't seen the mark.
  - A cornered mark is *defiant*, *begs* or is *bitter*.
- **Branches.** Ren's choices. Each is an activity, and some change the world through `ApplyBranch`:

  | Activity | What it does |
  |---|---|
  | accept | `Accept` |
  | track | follow a lead to a level. A true lead (fresh or stale) finds the mark. A **wrong** one is a cold trail: a local who hasn't seen them, then back to the next witness, or the hunt stops for now |
  | question | ask another witness. The last witness offers no free way to the mark |
  | fetch | bring a good to a level: `DeliverGoods`, tuned by `fetch_volume`. It costs Ren the load at the cheapest level's price (`Branch::cost`, from `FetchCost`), which the game charges |
  | capture / kill / take the bribe | `Resolve` |
  | decline / refuse / leave | move the story only |

  Choice labels are templated, never generated. Every path ends: there are no loops. The bribe is heard once, and "No deal" means capture or kill. A choice whose world action fails (an Accept the sim refuses) doesn't move the story.

Facts that matter to play are **fill-ins** the game renders, so the model can't get them wrong:

| Fill-in | Holds |
|---|---|
| `{mark}` | the mark's name |
| `{where}` | the witness's own lead, the same one the UI shows |
| `{bribe}` | the bribe amount |
| `{offence}` | the offence |
| `{victim}` | the person Ren took or killed |
| `{good}` | the good a witness wants |

The prompt gives each person fill-in's pronouns (`PRONOUNS: {mark} is she/her`). Talking to Ren, a "he" or "she" that doesn't match is rejected (`wrong_pronoun`). Using a fill-in to call out to the listener ("I'm nobody, {victim}.") is a role slip, and ".!" is bad punctuation.

The model never writes a name or a number. The witness slot *must* contain `{where}`, and must not name any other level.

People outside any story get **crowd barks**: idle talk, a hunter passing, recognising Ren. A mark's crowd barks never mention their contract, so they can't give the mark away before the scan does.

**Named cast never get generated lines.** They are authored only, and are left out of every arc and crowd list.

**How many NPCs get a story is a tuning knob.** Each part in a story (mark, requester, witness, kin, the local on a cold trail) costs generated lines and sim attention. So the budget is global (the engine carries the active story wherever Ren is), in `Tuning.h`, which mirrors `DA_Tuning`. It replaced the per-level caps (`story_arcs_per_level`, `story_cast_per_level`); see `STREAMING.md` section 5.

| Key | Default | What it caps |
|---|---|---|
| `story_active_max` | 1 | Story slots: full branching stories at once. Accepted contracts always take one; spare slots go to simmering skeletons. Set by hardware tier (1 / 2 / 3). |
| `story_cast_max` | 12 | NPCs across all active stories who can hold a part at once. |
| `story_witnesses_max` | 3 | Witnesses one story asks. |
| `crowd_voices_per_level` | 4 | NPCs per level outside any story who get generated barks. |

The accepted contract always gets its story, and its mark always holds a part. Every other part is given out in priority order (the accepted contract, then the board) while the level has room. A witness, kin or local who doesn't fit is left out, and a requester who doesn't fit gets no hook or aftermath. `StoryCast` records who holds a part. Crowd barks only go to people who don't.

To get more emergent narratives on stronger hardware, raise these values. In the test world, 1 story slot gives 1 story with 5 parts; 3 slots give 3 stories with 17 parts.

**Some slots are authored, not generated** (`IsTemplatedKind`, from review 2 change 5): `bark.spots_ren`, `bark.gossip`, `mark.spotted` and `requester.*`. They use `TemplateLines` (DRAFT) and are never sent to the model. Every other slot falls back to `TemplateLines` when no generated line passes.

**Lines must fit their stance** (`FitsStance`, reject `wrong_stance`). These are cheap word checks:
- a `begs` line pleads, and doesn't call Ren a dog;
- a `relieved` line isn't in chains;
- an `unsure` line hedges and a `tells` line doesn't;
- a `stale` line says it was a while ago;
- `refuses` and `cold` lines say no.

## 1. The one rule

**The simulation decides; the model only phrases.**

Morpheus decides everything that matters:
- facts and outcomes
- who knows what, and who believes something wrong
- every number
- the shape of a conversation and the player's choices
- consequences

The model turns a structured request into words. So:

- **Changing the model changes how people sound, never what happens.** Saves, the world and the tests don't depend on which model is installed.
- **The game is complete with no model at all.** Every line slot has an approved template. The model is an upgrade to the voice, not a dependency.
- **Nothing is generated while the player waits.** Lines are written while the character is away from Ren. In an encounter the game only looks lines up.

## 2. The pipeline

```
Morpheus sim (deterministic, never reads lines back)
  │  events, beliefs, ties, presence
  ▼
1 Context builder   persona card: who they are, what THEY believe, allowed names/numbers
2 Job planner       which lines are stale, for whom, how urgent
3 Scheduler         when to run, within the measured hardware budget
4 Backend  ◄─ swap  the model (or templates, or a fake for tests)
5 Validator         rejects lines that break the card
6 Line cache        keyed by fingerprint, saved beside the world
  ▼
7 Runtime picker    in the encounter: cached line, else template. Never calls the model.
```

| Stage | Lives in | Model-specific? |
|---|---|---|
| 1 Context builder | Morpheus core | No |
| 2 Job planner | Morpheus core | No |
| 3 Scheduler | Morpheus core (reads backend speed) | No, it only reads measured numbers |
| 4 Backend | Plug-in behind an interface | **Yes, the only part that is** |
| 5 Validator | Morpheus core | No |
| 6 Line cache | Morpheus core, saved by the game | No (records which model wrote each line) |
| 7 Runtime picker | Unreal game code | No |

## 3. What runs through the model

Each job is a fixed kind of writing. The sim supplies the structure and the facts; the model writes only the words.

| Job | The sim supplies | The model writes | Size | Minimum tier |
|---|---|---|---|---|
| **Barks** | slot (idle, spots Ren, recognises Ren, flees, cornered, bargaining, ambush, witness), mood, 1–3 card facts | 1–3 variants per slot | ≤ 14 words each | 1 |
| **Conversation sequences** | the tree: nodes, Ren's choices, what each choice does, the fact each node may reveal | the NPC line at each node | ≤ 40 words a node, 3–6 nodes | 2 |
| **Rumour retelling** | the rumour as this persona heard it, distortion included | how this person tells it | ≤ 30 words | 2 |
| **Street talk** | two personas, a district event, their stances | a 2–4 line exchange | ≤ 60 words | 3 |
| **News board** | a world event and its district | one headline and one line | ≤ 25 words | 3 |
| **Contract brief flavour** | the bounty | **not generated** while the rule "Isaac approves every bounty brief" stands; briefs stay templated | none | none |

The model never writes:
- new names (people, factions and places come from the sim)
- numbers (prices, pay and debt go in as placeholders, filled at display time)
- which choices Ren has or what they do
- anything the persona doesn't believe

**Conversation sequences are set trees, not chat.** The player picks from choices the sim built, so there is no free typing and no live generation. Lines may hold fill-ins like `{price}` or `{mark_name}`, so small changes need no rewrite.

**Each conversation the sim needs to build:**
- **Greeting.** Its tone comes from opinion of Ren.
- **Lead.** A witness tells where they saw the mark, which may be wrong.
- **Bargain.** The mark offers a bribe; Ren can take it, refuse it or push.
- **Grudge.** Someone Ren wronged; Ren can talk it down or it turns to a fight.
- **Plea.** The cornered mark.
- **Requester.** The person who posted the contract, at hand-in.

## 4. Making the model swappable

### 4.1 The backend contract

One interface. Everything above and below it is model-agnostic.

```cpp
struct VoiceRequest {
    JobId       id;
    JobKind     kind;            // Bark, Sequence, Rumour, StreetTalk, News
    std::string card;            // persona card, structured JSON, same for every model
    SlotSpec    slot;            // what to write, limits, allowed facts
    int         maxOutputTokens;
    uint64_t    seed;            // same model + same seed -> same text (best effort)
};

struct VoiceResult {
    JobId       id;
    enum class Status { Ok, Failed, Cancelled } status;
    std::vector<std::string> lines;
    int    promptTokens = 0, outputTokens = 0;
    double seconds = 0;
};

struct BackendInfo {
    std::string modelId, profileVersion;
    int    qualityTier;          // 0 templates .. 3
    int    contextTokens;
    double tokensPerSecond;      // measured on this machine, not claimed
    double tokensPerWord;        // measured on this model's tokenizer
    bool   constrainedOutput;    // can force the {"lines":[...]} shape
    std::set<JobKind> jobs;      // which jobs it is trusted with
};

class IVoiceBackend {
public:
    virtual ~IVoiceBackend() = default;
    virtual BackendInfo Info() const = 0;
    virtual bool Submit(const VoiceRequest&) = 0;   // never blocks
    virtual bool Poll(VoiceResult& out) = 0;        // never blocks
    virtual void Cancel(JobId) = 0;
};
```

**Backends:**
- **TemplateBackend:** tier 0. Always present, and also the fallback.
- **FakeBackend:** for tests. Deterministic, and can be set to emit bad lines on purpose.
- **LocalModelBackend:** runs any local model file through a runner such as llama.cpp.
- **RemoteBackend:** optional and off by default. Only if Isaac ever allows a network model (V4).

### 4.2 The model profile (data, not code)

Swapping the model means a new model file plus a profile file. No rebuild, and the sim is unchanged.

```json
{
  "model_id": "example-3b-q4",
  "file": "Models/example-3b-q4.gguf",
  "licence_ok_for_shipping": true,
  "prompt_format": "chatml",
  "stop": ["</s>"],
  "context_tokens": 4096,
  "sampling": { "temperature": 0.8, "top_p": 0.9 },
  "grammar": "Voice/lines.gbnf",
  "quality_tier": 2,
  "jobs": ["Bark", "Sequence", "Rumour"],
  "variants_per_bark": 2,
  "style_prompt": "Voice/style_mirethe.txt"
}
```

- **The persona card is the same for every model.** Only a small prompt formatter turns it into the format a given model expects (chat template, wording that suits it), and that is chosen by `prompt_format`.
- **Constrained output (a grammar) forces the reply into `{"lines":[...]}`.** Small models break format often without it. Models that can't be constrained get the stricter validator path and one retry.

### 4.3 Run the model in its own process

Recommendation: the game starts the model runner as a child process and talks to it over a local pipe. This gives:
- **Crash isolation:** a model crash or out-of-memory error drops to templates, and the game keeps running.
- **Swapping and updating the runner without rebuilding the game.**
- **CPU or GPU placement chosen at launch.**
- **Licences stay separate** from the game binary.

This needs a new plugin or process launcher, which is a Tier 3 change. **It needs Isaac's yes (V2).**

## 5. Hardware tiers and choosing one

| Tier | Example hardware | Backend | What's on |
|---|---|---|---|
| 0 | Anything; minimum spec | Templates | All slots, approved template variants |
| 1 | CPU only, 16 GB RAM | ~1–3B, 4-bit, CPU | Barks for top-priority personas (mark, avengers, witnesses) |
| 2 | Mid GPU with spare VRAM | ~3–8B, 4-bit, GPU | Barks for the level, plus sequences and rumour retellings |
| 3 | Large GPU, or a second GPU | Larger model | Everything, including street talk and the news board, with more variants |

The sizes and speeds are assumptions until we measure on real machines.

**Choosing a tier:**
1. **On first launch, or after the model or driver changes,** run a fixed benchmark. It runs three set cards while the game renders a benchmark scene, and measures tokens per second, VRAM headroom and frame-time cost.
2. **Pick the highest tier** whose budget fits and whose frame-time cost stays under a limit, set in `DA_Tuning`.
3. **The player can lower the tier in options.** Raising it above what the hardware passed shows a warning.
4. **Each session,** the scheduler keeps a running average of the real speed and adapts. A slower machine does less; it never stalls.

## 6. Planner and scheduler

### 6.1 Presence

The game reports Ren's level and nearby actors. Each persona is in one of three states:

| State | Meaning | Generation |
|---|---|---|
| Present | in the encounter, or within talk range | **never**; jobs for them are paused or cancelled |
| Nearby | same level and sub-area | allowed, high priority (likely to meet soon) |
| Away | everyone else | allowed |

### 6.2 Fingerprints: what makes a line stale

Each slot depends on a small set of facts. Those facts are hashed into two fingerprints:

- **Hard (facts):**
  - their faction and role
  - a bounty on them, or one they posted
  - what they believe about Ren and the mark
  - grudge and sworn status
  - alive or dead, and their level

  A change makes the old line **unusable**: it could say something false. The template stands in until the line is rewritten.
- **Soft (tone):**
  - mood, hunger, and unrest on their level

  A change makes the old line **usable but due**: it is rewritten when there is spare budget.

### 6.3 Priority

`priority = base × staleness × presence`

| Who | Base |
|---|---|
| Mark of Ren's accepted contract | 100 |
| Sworn avenger on Ren's level or the next | 80 |
| Witness holding a lead on an accepted contract | 70 |
| Requester of an accepted contract | 60 |
| Personas on the level Ren is heading to | 50 |
| Recurring named cast | 40 |
| Everyone else | 10 |

Presence multiplies it: nearby ×2, away ×1, present ×0.

### 6.4 Windows and budget

| Window | When | Budget |
|---|---|---|
| Big | a shift advances (contract close, lift ride, rest) | measured tokens/s × window length × 0.7 |
| Trickle | free roam | a capped tokens/s, so frame time holds |
| Hold | in a conversation or combat | only jobs for away personas, and only at tier 2 or above where the benchmark showed no frame-time cost |

The planner fills each window by priority. Whatever doesn't fit waits, and its slots use templates meanwhile.

If a persona's hard fingerprint changes mid-job, that job is cancelled and requeued.

**Lift rides and rest double as loading time for the voice.**

## 7. Validator

Every generated line passes these checks before it's cached:

1. **Shape:** it parses, has the right number of lines, and stays under the length limit.
2. **Names:** every proper noun is on the card's allow-list. This also stops it inventing people or factions.
3. **Numbers:** no digits; numbers only through placeholders.
4. **Knowledge:** no terms from the card's "doesn't know" list. That list holds the true facts this persona doesn't hold, such as the mark's real location when they only heard a wrong rumour.
5. **Cast:** protected cast are only mentioned in the ways their card allows.
6. **Tone:** a per-persona word list, plus a global blocked list.
7. **Meta:** no talk of AI, models, games or the player.

**On a failure:** retry once with a new seed. If it fails again, use the template. Every reject is logged per model, and those logs feed the eval gate in section 10.

## 8. Line cache and model upgrades

Key: persona + slot + hard fingerprint.

Each entry stores:
- the lines
- the soft fingerprint
- the model id, profile version and quality tier
- the validator result
- the review status

Rules:
- **Saved beside the save game, as its own file.** Losing it is harmless; it regenerates. The world's state hash never includes it.
- **Upgrading the model:** lines from a lower tier stay valid. They are rewritten using spare budget, highest priority first.
- **Downgrading:** higher-tier lines are kept until their fingerprint changes.
- **Size cap** set in `DA_Tuning`. Dead or departed personas are dropped first.

## 9. Approval (refines D2)

The L0 rule says Isaac approves every line of dialogue. Runtime generation can't meet that line by line, so the same pipeline supports three modes:

| Mode | How it works | Meets L0 as written? |
|---|---|---|
| **A. Author-time** | The pipeline runs at dev time over many generated worlds. Lines are reviewed in a tool, and approved lines become the template pool. No model ships with the game. | Yes |
| **B. Bounded runtime** | Isaac approves the slot specs, style guide and templates. The validator enforces them. Cached lines are sampled for review in dev builds. | No; it needs an L0 change |
| **C. Mixed** | Barks are generated at runtime (low risk, short). Sequences come from the approved author-time pool. | Needs an L0 change for barks only |

**Decided: B first, then A where time allows.** The code is the same for both. Under B the game ships a model and the checks in section 7 stand between it and the player; under A the same pipeline fills the approved template pool at dev time.

## 10. Accepting a new model (the gate)

Run `morpheus_voice_eval` on the target hardware before any model gets a profile. It has to pass:

| Check | Pass |
|---|---|
| Validator pass rate on 200 golden cards | ≥ 95 % |
| Knowledge leaks on the golden set | 0 |
| Speed and VRAM on the target PC | fits the tier it claims |
| Frame-time cost while the benchmark scene renders | under the `DA_Tuning` limit |
| Human read of 30 samples | Isaac signs off on the voice |
| Licence | allows commercial redistribution |

The golden cards come from real Morpheus worlds (fixed seeds), so they cover what the game actually asks.

## 11. Determinism

- The sim never reads lines, so the world is identical with any model or none, and the existing determinism tests still hold.
- With the same model, seed and card, the output should be the same, which helps bug reports. This is best effort: GPU maths can differ between drivers.
- All tests use FakeBackend or TemplateBackend, never a real model.

## 12. Build order

Everything up to step 6 can be built and tested here with no model.

1. **Presence and fingerprints** (hard and soft) in Morpheus.
2. **Persona card, slot specs and the conversation-tree schema,** including the "doesn't know" list.
3. **Job planner and scheduler** with windows, priority and budget, driven by FakeBackend.
4. **Validator, cache and TemplateBackend.**
5. **Backend interface and the profile loader.**
6. **`morpheus_voice_eval`** with golden cards, plus the author-time export for mode A.
7. **LocalModelBackend in a child process, plus the Unreal subsystem.** This is Tier 3: it needs Isaac's yes (V2).

Tests to add with the build:
- No job is ever planned for a present persona.
- A hard fingerprint change makes a cached line unusable and falls back to the template.
- A soft change keeps the line.
- The runtime picker never waits on a backend.
- The queue order follows priority.
- The budget is never exceeded.
- The validator rejects unknown names, digits and knowledge leaks.
- Swapping FakeBackend for TemplateBackend changes no world state hash.
- The cache survives a save and reload.

## 13. Decisions for Isaac

| # | Decision | Options |
|---|---|---|
| V1 | Approval mode (refines D2) | **Decided: B (bounded runtime), then A (author-time pool) where time allows.** Needs the L0 line "Isaac approves every line of dialogue" reworded to cover approved slot specs, style guide and templates; L0 is Isaac's file. |
| V2 | Model in a child process with a new plugin (Tier 3) | yes / no |
| V3 | Is a template-only game acceptable at minimum spec? | yes (recommended) / no |
| V4 | Ever allow a network model? | never / opt-in |
| V5 | First model family to evaluate | must pass the licence check first |

## 13a. Ren's card and pronouns

**Ren Vale is he/him.** This is Isaac's decision of 2026-12-21. `knowledge/L0.md` and the GDD still say "their"; Isaac's own files are to be updated to match.

Ren has a fixed card, `RenCard()` in `Voice.h`. Ren is fixed (L0), so the card is authored, and the simulation never generates or changes it. It has two parts:

- **Public facts** are what anyone in Mirethe could know: a Ledger bounty hunter climbing the city. These go into every prompt where the character recognises Ren.
- **Private facts** are his story from L0: raised a thief in the Quiet Hand, sold to the Ledger by his father Teodor, working off the bond to win a ship. They are kept for Ren's own lines and for the writers. **They are never sent with a crowd character's prompt,** and a test enforces this.

In the `spots_ren` slot the character doesn't know Ren, so the prompt describes only "a man (he/him) this character does not know" and never gives his name.

Every crowd character also gets fixed pronouns, so the model never guesses:
- They are derived from the character's name, so the world's state and its state hash are unchanged.
- The split is 45% he, 45% she and 10% they.
- Witness prompts give the mark's pronouns too.

## 14. First text test: Qwen3-1.7B (2026-12-21)

Model: Qwen3-1.7B, official GGUF, Q8_0 (1.8 GB, Apache-2.0), on llama.cpp. Hardware: a 4-core cloud CPU, no GPU, so treat the speed as the floor. World: seed 11, 60 days, Ren closing a contract every two days; the 12 personas with the highest priority; 48 bark slots.

| Run | What changed | Lines passed | Slots filled (≥ 2 good lines) | Fall back to template |
|---|---|---|---|---|
| 1 | 2 lines a slot, every fact on the card | 50 % | not measured | not measured |
| 2 | only the facts each slot needs; a hunter Ren isn't recognised as never hears Ren's name | 56 % | not measured | not measured |
| 3 | ask for 4, keep the ones that pass; reject other scripts and witness contradictions | 66 % | 35 of 48 (73 %) | 10 of 48 (21 %) |

Speed: about 19 output tokens a second here, 4.5 s a slot when asking for 4 lines, so about 18 s for a persona with 4 slots. It costs about 1.6 tokens per spoken word once the JSON wrapper is counted, against the 1.3 I'd assumed for plain text.

What the checks caught: lines over the word limit (the most common), a witness naming a level other than the one they believe, a line drifting into Chinese characters, and invented names.

Some problems pass the checks. They are the honest limits of a 1.7B model:
- **Invented facts in allowed words.** For example, "The Freightline Union's got a new leader". A name check can't see these.
- **Role slips.** A cornered mark said "You're gonna pay for what you did, Sev", using their own name as if they were the hunter.
- **Sameness.** Many lines are built the same way ("X's got a new client, I swear").

The review (`reviews/VOICE_REVIEW.md`) found that only about 10 % of the "passing" lines were shippable. It led to the story structure in section 0 and to these changes:
- fill-ins for every fact, and stances chosen by the sim;
- first-person facts with an explicit speaker, listener and intent, so second-person facts no longer cause role slips;
- draft approved examples per kind of line;
- the checker fixes, and rejecting straight copies;
- per-line fingerprints;
- per-line seeds;
- a model profile file;
- full timing.

The second run is in section 15.

**How to run it:**

```
python3 Morpheus/tools/fetch_model.py
llama-server -m Morpheus/models/Qwen3-1.7B-Q8_0.gguf -c 4096 --jinja --port 8080
morpheus_voice --seed 11 --days 60 --emit requests.jsonl
python3 Morpheus/tools/voice_run.py requests.jsonl results.tsv --profile Morpheus/data/voice_profiles/qwen3.json
morpheus_voice --seed 11 --days 60 --check results.tsv --story story.md
```

`llama-server` comes from llama.cpp, built from source or taken from its releases. The world is deterministic, so `--check` rebuilds the exact cards the requests were made from.

## 15. Second run: the story structure (2026-12-21)

The same requests went to three models. There were two worlds: seed 11 (33 requests, 6 crowd barks) and seed 7 (41 requests, 4 crowd barks). The test machine was a 4-core CPU. Each request asks for 4 candidates and keeps the ones that pass the checker. The storyboards are in `data/voice_runs/`. Each one prints every arc as a branching story, with the best 2 lines per node.

| Model (licence Apache-2.0) | Candidates that pass | Nodes with a full / short / template line | Time per request | Speed |
|---|---|---|---|---|
| Qwen3-1.7B Q8_0 | 59–60 % | 26/1/6 and 32/2/7: 17–18 % template | ~4.8 s (prompt 1.6 + gen 3.0) | 18.7 tok/s |
| Qwen3-1.7B Q4_K_M | 53–57 % | 21/3/9 and 28/9/4: 10–27 % template | ~5.9 s | 14.2 tok/s |
| Qwen3-4B Q4_K_M | 70 % | 25/3/5 and 34/3/4: 10–15 % template | ~12.8 s (prompt 3.2 + gen 9.5) | 6.8 tok/s |

Each request is about 460 prompt tokens and 55–65 output tokens. The fixed part of the prompt comes first, so llama.cpp's prompt cache reuses it.

The first run's pass rate was 50 %. The checker is now much stricter, and adds copied lines, clichés, world errors and role slips, but more lines pass than before.

What the rejects were:
- **Copies.** Copying a fact or an example word for word is the biggest reject. It is 32–48 per run, and it is caught.
- **Missing fill-ins.** These come next, mostly `{where}` on stale witnesses with the 1.7B.
- **Too many sentences.** This is mostly the 4B.

What reading the storyboards shows:
- **The 4B** stays in the speaker's role, keeps the fill-ins, and follows the stance. A refusing witness says "{mark} is one of mine. You don't get that kind of info." A cornered mark says "They want me for theft. I didn't have a choice."
- **The 1.7B** passes the checks less often and is flatter. It invents places in lower case ("the docks", "alleyways"), and it stuffs the style words in ("{bribe}, purifier.").
- Q4 1.7B is *slower* than Q8 here, because Q4 dequantising costs CPU on this machine. On a GPU or Apple silicon the order may flip.

Where this leaves the tiers:
- **Recommendation:** the 4B on desktop/High, the 1.7B Q8 on Low/handheld, and templates on Minimum.
- **Timing:** generation happens while the player is away, so 12.8 s per line set is fine for a contract's 10–15 nodes, run between shifts. At about 2–3 minutes per arc on CPU, it is still faster than a player gets to a contract.

The second review is in `reviews/VOICE_REVIEW_2.md`.

## 16. Third run: after the second review (2026-12-21)

What changed, following `reviews/VOICE_REVIEW_2.md` changes 1–4 and part of 8:

**Wiring:**
- The requester is never a witness.
- Accepted contracts start at the search.
- Wrong leads become cold trails.
- The last witness gives no free path to the mark.
- Fetches have a price.
- The bribe is heard once.
- A failed action doesn't advance the story.
- There are no loops, and a test walks every path.

**Pronouns.** Each fill-in's pronouns are in the prompt, and mismatches are rejected.

**Wording that caused slips:**
- Intents no longer say "one of yours" or "he brings".
- Aftermath facts state the outcome.
- Recognise facts are in the second person.
- The style-word list is gone.
- A fill-in used to call out to the listener is rejected, and so are ".!" and the like.

**Themes.** Theft is now survival or greed, depending on whether the mark's level is going short.

Same worlds as section 15. New storyboards are `data/voice_runs/story3_*`.

| Model | Pass | Template fallback (before → now) | Time per request |
|---|---|---|---|
| Qwen3-1.7B Q8_0 | 59–65 % | 17–18 % → **6–12 %** | 4.7 s |
| Qwen3-4B Q4_K_M | 68–74 % | 10–15 % → 12–16 % | 11.6–12.3 s |

What changed in the results:
- The 1.7B's fallback rate fell by about half, because nodes with nothing it could say well are gone or easier.
- The 4B's main reject is now too many sentences (24 in one run), which costs nothing but time.

What's left, from review 2 changes 5–8:
- **Template the weak slots:** crowd `spots_ren`, `mark.spotted` and `requester.*`. These are still the flattest lines.
- **Stance checks per kind.** For example, "begs" must plead.
- **Catch near-copies:** "I paid and I'm free. Thanks, Ren." passes as a fact plus two words.
- **A human S/W/X label set as a regression gate.**

The tier advice from review 2 stands:

| Tier | Choice |
|---|---|
| Low | Templates, or 1.7B Q8 on the narrow arc slots behind the approver |
| Mid | 4B Q4 |
| High | 4B Q8, or an 8B to try |

Drop 1.7B Q4_K_M.

## 17. Fourth run: authored weak slots, stance checks, story budget (2026-12-21)

This run uses the same worlds as before, with the default story budget: 2 stories and 10 story NPCs per level, and 4 crowd voices per level. The weak slots (`bark.spots_ren`, `mark.spotted`, `requester.*`) are now authored. That cut the model's work by about 30%: 31 → 21 and 40 → 28 requests. Every slot now has a line, generated or authored. Storyboards are `data/voice_runs/story4_*`.

| Model | Pass | Slots on the fallback template | Requests | Time per request |
|---|---|---|---|---|
| Qwen3-1.7B Q8_0 | 59–64 % | 10–18 % | 21 / 28 | 5.4–5.6 s |
| Qwen3-4B Q4_K_M | 67–69 % | 14–19 % | 21 / 28 | 13.6–14.0 s |

What the results show:
- **Stance check:** the new check (`wrong_stance`) caught 4–5 lines per run that the other checks passed, for example a "begs" mark who doesn't plead.
- **Fallback rate:** it reads a little higher than in section 16. The easy slots are now authored, so the rate is measured only over the harder ones that remain.
- **Pass and fallback rates are not quality scores.** For example, the 1.7B's lines can get past every check and still be flat. The next real gauge is a human S/W/X label set.

## 18. Model per tier (decided, 21 Dec 2026)

| Tier | Model |
|---|---|
| Mid and high | Qwen3-4B Q4_K_M, for all generated slots |
| Low | Qwen3-1.7B Q8_0 for the narrow story slots only (witness, refusal, trade, cornered, bargain, kin), behind approval; templates for the rest |
| Minimum | Templates only |

Qwen3-1.7B Q4_K_M is dropped. All figures were measured without the game running, so re-measure with UE loaded before fixing the thresholds.
