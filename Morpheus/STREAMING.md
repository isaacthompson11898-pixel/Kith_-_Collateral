# Morpheus × World Partition: areas, crowds, promotion and story slots

Status: **plan, not built.** It touches the Unreal module (`KithCollateral`) and Morpheus's world generation, so building it needs Isaac's go-ahead. It follows on from `VOICE.md`.

## 1. The goal

Every streamed section of a level is a living place. It is mostly a procedural crowd going about its routines. A few of those people can be **promoted** into real characters when Ren deals with them in a way that matters. Only the contract Ren is on runs as a full story, unless the hardware has room for more.

There are three rules:
1. **Generative systems lock everything; the AI only writes the words.** Procedural, deterministic systems pick who a character is, what story they're in, where they are in it, and what they want. The language model writes dialogue inside those locks. This is the `VOICE.md` rule ("the sim decides; the model phrases"), extended to the crowd.
2. **Loading never changes the world.** Streaming only reads from the sim. Only Ren's actions change it.
3. **Every cost is a tuning field.** Crowd size, residents, promotions and story slots are all in `DA_Tuning`, and the hardware tier sets them.

## 2. Areas

Each level is one World Partition map (L0). Inside it, level design places **areas**: named sections such as a market, a stairwell or a dock yard. Each one is marked with an area volume and has a data row.

```
Level (World Partition map)  ->  Area (authored volume + data row)  ->  People (crowd, residents, story NPCs)
```

**Area volumes, not the World Partition cell grid.** Cells are a loading grid with no meaning. The game checks which areas overlap the loaded cells and treats those areas as loaded.

An area's data row (JSON → DataTable, the GDD pipeline) holds:

| Field | What it is |
|---|---|
| `id`, `level` | The area, and the Morpheus `District` it belongs to |
| `mix` | Weighted character types: job, faction, age and wealth range, and the clothing variants the scan describes |
| `spots` | Activity spots (stalls, queues, benches, lift landings), as Smart Objects in the map |
| `neighbours` | Connected areas, including lift links to other levels |
| `routines` | Per character type: which spots, at which shift |
| `crowd_scale` | This area's crowd density relative to `crowd_density` (a busy market against a quiet stair) |

## 3. Three kinds of NPC

| Kind | Who | How many | Simulated by | Ren can… |
|---|---|---|---|---|
| **Crowd** | Generated on load from the area `mix`. Not in Morpheus. | Most: `crowd_density` × `crowd_scale` | Nothing outside the loaded area. Mass AI routines on the area's spots. | get a bark and a reaction. A scan finds nothing. |
| **Resident** | A real Morpheus persona who lives or works in the area | `residents_per_area` (start at 15–25) | Morpheus: job, debt, hunger, memories, rumours, opinion of Ren | get a type bark, recognition, and name and job on scan. They remember him. |
| **Story NPC** | A resident with a part in an active story | `story_cast_max` in total | Morpheus plus the story arc (`Story.h`) | play full branching scenes with generated lines. |

**The same faces every visit.** The crowd is seeded by area and in-game day, so the same stall keeper is there each morning. Nothing about them is saved.

**Named cast stay authored only** (`VOICE.md` section 0). They are never crowd and never promoted, and they never get generated lines.

## 4. Promotion

Promotion is what makes the city feel alive. It is limited so it can't flood the sim.

### 4.1 Crowd → resident: meaningful interactions only

These promote someone:
- Ren **scans** them and acts on it.
- Ren **questions** them: asks about a mark, or asks around.
- **Violence:** Ren threatens, hits, shoots at or takes them down, or they're caught in a chase he caused and hurt by it.
- **Help:** Ren helps them, gives them goods, or saves them.
- **Witnessing:** they see Ren capture or kill someone up close.

These don't: bumping, walking past, being nearby when nothing happens. Those get a reaction only.

**A promotion budget keeps the load down.**
- `promotions_per_area_shift` limits each area per shift.
- `promotions_pool` limits the whole city, refilling at `promotions_pool_refill` per day.

When the budget is spent, a meaningful interaction still gets its reaction, but the person stays crowd. Ren's action still reaches the sim as an anonymous event (`a docker was hurt on the Docks`), so rumours and unrest still move.

**What a promotion creates.** It creates a Morpheus persona from the crowd member's seed, so the face, clothes, character type and area stay the same. It adds a home and a work spot from the area's `routines`. Its first memory is the interaction that promoted them: a grudge, a debt of thanks, or fear.

### 4.2 Resident → story NPC

A resident becomes a story NPC when an **active** story needs someone in their area. Examples: a witness, the local on a cold trail, the mark's family, or a requester for a story warming up. Residents Ren has already dealt with are picked first. That is how the docker he shoved three contracts ago becomes the witness who won't talk to him.

### 4.3 Back down

| Step | When |
|---|---|
| Story NPC → resident | The story ends. Their memories stay. |
| Resident → crowd | The area is over `residents_per_area`. The resident Ren dealt with least, and longest ago (past `resident_forget_days`), drops out of the sim, and the spot goes back to the crowd. Anyone with a live grudge, debt, tie or story part is kept. |

### 4.4 Rules

- **Only Ren's actions promote.** Promotion is a sim action like `Accept`. It is deterministic and gets saved.
- **The crowd-to-full-character swap** (a Mass agent becomes a full Character actor) is the hardest technical part. Prototype it first (feasibility review, item 2). The persona ID moves with the agent, so a scan, a lead and a memory all point at the same person.

## 5. Story slots

### 5.1 How many stories run

`story_active_max` sets how many contracts run as full stories (branching nodes, generated lines, story NPCs):

| Tier | Value | What runs |
|---|---|---|
| Low | 1 | The contract Ren is on, only |
| Mid | 2 | Also the top board contract: its hook is ready when Ren looks |
| High | 3 | Also one story warming up in the background, so the next one starts at once |

This replaces `story_arcs_per_level` and `story_cast_per_level` from `VOICE.md` section 0. The story budget becomes global, because the engine carries the active story wherever Ren is. `story_witnesses_max` and the story NPC cap (`story_cast_max`) stay.

### 5.2 Skeletal storylines (everything else simmers)

The sim keeps making events, grudges, debts and contracts everywhere. A story that isn't active is kept as a **skeleton**: generated, locked, but with no dialogue nodes and no generated lines.

| Skeleton field | From |
|---|---|
| theme | `ThemeOf` (survival, debt, greed, revenge, loyalty, ambition, justice) |
| premise | the event chain (`{mark}`, offence, level, area) |
| mark, requester | personas; the requester may be a resident Ren knows |
| known people | residents tied to the mark or the event |
| rumour | the one-line version people would pass around |

A skeleton surfaces in two ways. Each is a toggle, and both are on by default:
- **On the board:** a plain board entry, built from the skeleton. Its brief is templated.
- **As gossip:** residents and crowd in nearby areas mention it in barks, built from the skeleton's rumour and the speaker's character type. For example, "Heard {mark}'s been skimming the water ration." These are template lines with fill-ins, so the model isn't needed.

**Picking the next story.** When a story ends, or when Ren accepts a contract, the skeleton becomes a full arc (`BuildArc`). The next skeleton to warm up is scored by:
- how many people in it Ren already knows (promoted residents);
- director weight (`Bounties.cpp`);
- distance from Ren.

### 5.3 Hooks: mixed generation

A posted contract's hook (the requester asking Ren) is mixed:
- **Base:** an authored hook template for the theme and requester type, with the facts as fill-ins. It is always available, on every tier.
- **Generated where possible:** if the model has had idle time, or the tier keeps a second slot, the hook is generated in advance from the skeleton and goes through `CheckLine`. If no line passes, the base template is used.

So on low hardware, the hook is generated when Ren has been away long enough and templated otherwise. The accepted story is always generated where it can be, as in `VOICE.md`.

## 6. The lock: who decides what

| Layer | Decides | Built by | Locked before the AI sees it |
|---|---|---|---|
| Area recipe | which character types live here, and their routines | authored data | ✔ |
| Character generator | a crowd member's look and type (seeded); a resident's card (traits → speech habits, mood, pronouns) | procedural (Genesis, area seed) | ✔ |
| Story skeleton | theme, premise, mark, requester, who's involved | Morpheus sim | ✔ |
| Story arc | beats, nodes, roles, stances, branches and their activities | `Story.cpp` | ✔ |
| Line spec | listener, intent, facts, fill-ins, word limit | `Story.cpp`, `Voice.cpp` | ✔ |
| **Dialogue** | **the words** | **the language model** (or a template) | checked after |
| Checks | names, numbers, places, pronouns, stance, copies, role slips | `CheckLine`, `FitsStance` | reject → template |

The model can't change who someone is, what they know, what story they're in, or what Ren can do next. It only phrases the node it's given.

## 7. What each kind of NPC says, and who writes it

| Speaker | Line source | Model cost |
|---|---|---|
| Crowd | Barks per character type × mood × what the area is going through (shortage, unrest, gossip from skeletons). Written once per type, by hand or generated once and approved, then shared. | none at runtime |
| Resident | The same type barks, plus recognising Ren and remembering what he did (templated from memories) | none, or a small per-resident set when there's spare time |
| Story NPC | Generated per node (`VOICE.md`); authored for the weak slots | the only real per-person cost |
| Named cast | Authored | none |

## 8. Voice prefetch by distance

Lines are still generated while Ren is away (`VOICE.md`), in this order:
1. The active story's nodes, nearest area first.
2. Its likely next nodes: the areas its leads point to, and lift destinations.
3. The second-slot hook, or the warm-up story (mid and high tiers).
4. Per-type crowd and resident barks that aren't written yet.

## 9. Streaming flow

1. **An area enters the loaded set:**
   - Morpheus reports who is in it this shift: story NPCs at their scene spots, and residents on their routines.
   - The crowd fills the rest, seeded by area and day.
   - Barks are picked from the area's current state.
2. **During play:** a meaningful interaction checks the promotion budget. If there's room, it promotes; if not, it logs an anonymous event.
3. **An area leaves the loaded set:** the crowd is discarded, and residents carry on in the sim.
4. **Save:** Morpheus state holds residents, promotions, skeletons and the active story. The crowd needs nothing saved.

## 10. Tuning (all in `DA_Tuning`, all set by the hardware tier)

| Key | What it controls | Start |
|---|---|---|
| `crowd_density` | Extras per area, scaled by each area's `crowd_scale` | by tier |
| `residents_per_area` | Real people tracked per area | 15–25 |
| `promotions_per_area_shift` | Crowd → resident promotions per area per shift | 1–2 |
| `promotions_pool` | City-wide promotions available | by tier |
| `promotions_pool_refill` | Pool refilled per day | by tier |
| `resident_forget_days` | How long before an untouched resident can drop back to the crowd | by playtest |
| `story_active_max` | Full stories running at once | 1 / 2 / 3 |
| `story_cast_max` | Story NPCs across active stories | by tier |
| `story_witnesses_max` | Witnesses per story | 3 |
| `gossip_from_skeletons` | Simmering stories surface as gossip | on |
| `board_from_skeletons` | Simmering stories surface on the board | on |
| `hook_generate_when_idle` | Generate hooks in advance when the model is idle | on |

## 11. Build order (when approved)

1. **Morpheus:**
   - areas under `District`;
   - residents per area from the recipe;
   - `Promote` / `Demote` with budgets;
   - skeletons;
   - `story_active_max`;
   - tests for determinism and the caps.
2. **Text test:** run a season headless with scripted promotions, and check the storyboards pick known residents.
3. **Unreal prototype:** one area volume in the Foundation greybox, with Mass crowd and Smart Object routines, and one scan → promote swap.
4. **Bridge:**
   - load/unload hooks;
   - Morpheus queries;
   - the prefetch order.
5. **Barks:** per-type sets for the Foundation character types (for Isaac to approve).
6. **Measure:** frame time and model time per tier with the game running, then set the tier defaults.

## 12. Open questions for Isaac

1. How many areas per level? A guess is 4–8.
2. Can leads name an area ("the market on Foundation"), or only a level?
3. Is each area's mix fully authored, or generated from the level's mix with authored overrides?
4. Should a promoted person ever be shown as new to the player, for example with a name appearing on scan, or stay invisible?
5. The per-type crowd barks: written by hand, or generated once and approved?
