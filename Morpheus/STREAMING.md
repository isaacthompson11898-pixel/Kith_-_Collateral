# Morpheus × World Partition: wards, crowds, promotion and story slots

Status: **plan, not built.** It touches the Unreal module (`KithCollateral`) and Morpheus's world generation, so building it needs Isaac's go-ahead. It follows on from `VOICE.md`.

## 1. The goal

Every streamed section of a level is a living place. It is mostly a procedural crowd going about its routines. A few of those people can be **promoted** into real characters when Ren deals with them in a way that matters. Only the contract Ren is on runs as a full story, unless the hardware has room for more.

There are three rules:
1. **Generative systems lock everything; the AI only writes the words.** Procedural, deterministic systems pick who a character is, what story they're in, where they are in it, and what they want. The language model writes dialogue inside those locks. This is the `VOICE.md` rule ("the sim decides; the model phrases"), extended to the crowd.
2. **Loading never changes the world.** Streaming only reads from the sim. Only Ren's actions change it.
3. **Every cost is a tuning field.** Crowd size, residents, promotions and story slots are all in `DA_Tuning`, and the hardware tier sets them.

## 2. Wards: the city's postcode

Each level is one World Partition map (L0). Every place in it has a **ward** address, worked out from where it sits around the level's centre. It works like a postcode.

### 2.1 The address

```
Ring  ->  Segment  ->  Ward type  ->  Band
```

| Part | What it is | Values |
|---|---|---|
| **Ring** (`Q`) | Distance from the level's centre, in rings | `Q0` the centre (the core), `Q1` the first ring outside it, `Q2`, `Q3`… Past the last ring, where buildings thin out, is the **Outskirts** (`QX`). |
| **Segment** | Compass direction from the centre | `N`, `NE`, `E`, `SE`, `S`, `SW`, `W`, `NW`. `Q0` has no segment. |
| **Ward type** | What the ward is for | a fixed list per level (section 2.6) |
| **Band** | Height within the level's map | upper, mid, lower city |

The pieces are written two ways:
- **Code** (data, saves, leads): `FND-Q2-NE-MARKET-LOW`
- **Display** (UI, scan, dialogue fill-ins): *Ward 2 Northeast, Lower Market*

The outskirts need no type: `FND-QX-SW` is *the southwest outskirts*.

### 2.2 How the grid is made

The grid is generated in the editor, then level design checks it.
- **Rings:** each level map's centre point is the **geometric centre of its map bounds**, computed automatically. Rings are **2 km wide** (`ward_ring_width_m` = 2000, in `DA_Tuning`), so `Q0` is the core out to 2 km, `Q1` runs 2–4 km, and so on. Wider rings mean fewer, larger wards and fewer ward volumes to manage; raise the value if testing shows too many.
- **Where the outskirts start:** the density of streamed buildings sets this. When the grid is built, the tool measures the buildings that stream in per unit of ground in each ring segment (an outer segment covers more ground, so counts alone would mislead). Where that density falls below `ward_outskirts_frac` (0.25) of the level's median density per segment, the rest of that segment is Outskirts. It's relative, so it fits every map without an absolute number. There's no hand-placed boundary, so it follows the city as built: if level design adds buildings further out, the rings move out with them.
- **A note on scale:** with 2 km rings, a level map only a few km across has just the core and one or two rings. That's fine for now; narrowing the rings later gives more wards if a level needs them.
- **Segments:** each ring is split into eight 45° segments.
- **Ward type:** taken from the tags on the buildings inside the ward (e.g. a purifier building → water treatment). Level design can override it.
- **Band:** each building's floors are split into upper, mid and lower by height. A tall stack can hold several bands of the same ward.
- **Buildings carry their address:** each streamed building is tagged with its ward code when the grid is built. Streaming loads buildings; the game finds the loaded wards from them. The World Partition cell grid plays no part.

### 2.3 How many wards have people (until testing)

The grid gives every place an address: one core, plus 8 per ring, plus the outskirts. But only **4–8 wards per level are populated** (residents, routines, stories) until testing says otherwise. The rest are **crowd-only**: they have an address, a ward type and a generated crowd, but no residents. Ren passes through them; stories don't happen there.

Tuning: `populated_wards_per_level` (start 4–8). Raise it after testing to spread residents and stories further out.

### 2.4 The ward's data

Each ward has a data row (JSON → DataTable, the GDD pipeline):

| Field | What it is |
|---|---|
| `code`, `level` | The ward address, and the Morpheus `District` it's in |
| `type`, `ring`, `segment`, `band` | Its address parts |
| `populated` | Whether it has residents, or is crowd only |
| `spots` | Activity spots (stalls, queues, benches, lift landings), as Smart Objects |
| `neighbours` | The wards next to it (same ring, either side; the rings in and out; the bands above and below) and lift links to other levels |
| `crowd_scale` | Crowd density against `crowd_density`: the core and markets are busy, the outskirts quiet |

### 2.5 The character mix is generated

Nobody writes a ward's mix by hand. It comes from three inputs:
- **Ward type → jobs and factions.** A water treatment ward has purifier techs, guards and the faction that runs the water. A market has traders, hawkers, porters and thieves.
- **Ring → wealth and density.** The core is richer, busier and more watched. The outer rings are poorer and emptier. The outskirts have drifters, scavengers and people hiding.
- **Band → wealth again.** Upper city is better off than lower city, so the same Mirethe gradient shows within a level as well as between levels.

These rules are a data table. The generator is seeded by the ward code, so a ward always gets the same mix. It is an input the AI never sees as something to change: it only reads the speaker card it produces.

**Leads name the ward.** A witness says where the mark went by ward. `{where}` is now the ward's display name ("Ward 2 Northeast, Lower Market"), or a shorter form when the witness is vague ("up the northeast side"). The checker still allows a place in a line only through `{where}`. A Track branch leads to a ward, which gives the hunt more precision than a level did.

### 2.6 Ward types per level

These are built from the GDD's factions and environment kits. The grid tool picks a type from building tags, and level design can override any single ward.

| Level | Ward types |
|---|---|
| Foundation | fight pits, chem labs, housing stack, water treatment, scrap market, mine works, shrine |
| The Undertrack | transit platform, tunnel camp, sewer works, bunker, black market |
| Freightline Docks | depot, crane yard, customs gate, warehouse row, mechanic bay, dam works, waterfront |
| Halo Row | bazaar, canal market, nightlife strip, housing stack, clinic |
| Glasswater Exchange | office towers, vaults, data centre, plaza |

Each type maps to jobs and factions in the mix table (section 2.5). For example, fight pits and chem labs lean to the Ashgate Cartel, customs gate to the Freightline Union, and vaults to Meridian Holdings.

## 3. Three kinds of NPC

| Kind | Who | How many | Simulated by | Ren can… |
|---|---|---|---|---|
| **Crowd** | Generated on load from the ward `mix`. Not in Morpheus. | Most: `crowd_density` × `crowd_scale` | Nothing outside the loaded ward. Mass AI routines on the ward's spots. | get a bark and a reaction. A scan finds nothing. |
| **Resident** | A real Morpheus persona who lives or works in the ward | `residents_per_ward` (start at 15–25) | Morpheus: job, debt, hunger, memories, rumours, opinion of Ren | get a type bark, recognition, and name and job on scan. They remember him. |
| **Story NPC** | A resident with a part in an active story | `story_cast_max` in total | Morpheus plus the story arc (`Story.h`) | play full branching scenes with generated lines. |

**The same faces every visit.** The crowd is seeded by ward and in-game day, so the same stall keeper is there each morning. Nothing about them is saved.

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
- `promotions_per_ward_shift` limits each ward per shift.
- `promotions_pool` limits the whole city, refilling at `promotions_pool_refill` per day.

When the budget is spent, a meaningful interaction still gets its reaction, but the person stays crowd. Ren's action still reaches the sim as an anonymous event (`a docker was hurt on the Docks`), so rumours and unrest still move.

**What a promotion creates.** It creates a Morpheus persona from the crowd member's seed, so the face, clothes, character type and ward stay the same. It adds a home and a work spot from the ward's `routines`. Its first memory is the interaction that promoted them: a grudge, a debt of thanks, or fear.

### 4.2 Resident → story NPC

A resident becomes a story NPC when an **active** story needs someone in their ward. Examples: a witness, the local on a cold trail, the mark's family, or a requester for a story warming up. Residents Ren has already dealt with are picked first. That is how the docker he shoved three contracts ago becomes the witness who won't talk to him.

### 4.3 Back down

| Step | When |
|---|---|
| Story NPC → resident | The story ends. Their memories stay. |
| Resident → crowd | The ward is over `residents_per_ward`. The resident Ren dealt with least, and longest ago (past `resident_forget_days`), drops out of the sim, and the spot goes back to the crowd. Anyone with a live grudge, debt, tie or story part is kept. |

### 4.4 Rules

- **Only Ren's actions promote.** Promotion is a sim action like `Accept`. It is deterministic and gets saved.
- **The crowd-to-full-character swap** (a Mass agent becomes a full Character actor) is the hardest technical part. Prototype it first (feasibility review, item 2). The persona ID moves with the agent, so a scan, a lead and a memory all point at the same person.

### 4.5 Showing a promotion (decided)

It is shown quietly, never with a pop-up:
- **Scan:** a crowd member's scan gives only their type ("dock hand, no record"). After promotion it shows their name, job and ward, and one line of what they remember of Ren ("You put her brother in the lift"). Players see the city learning them without being told.
- **Visor contacts:** promoted people appear in a **Known faces** list, sorted by ward, with how they feel about Ren (afraid, grudge, owes you).
- **No reward or marker.** Promotion is never a goal to chase. It just happens because Ren did something that mattered.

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
| premise | the event chain (`{mark}`, offence, level, ward) |
| mark, requester | personas; the requester may be a resident Ren knows |
| known people | residents tied to the mark or the event |
| rumour | the one-line version people would pass around |

A skeleton surfaces in two ways. Each is a toggle, and both are on by default:
- **On the board:** a plain board entry, built from the skeleton. Its brief is templated.
- **As gossip:** residents and crowd in nearby wards mention it in barks, built from the skeleton's rumour and the speaker's character type. For example, "Heard {mark}'s been skimming the water ration." These are template lines with fill-ins, so the model isn't needed.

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
| Ward recipe | which character types live here, and their routines | authored data | ✔ |
| Character generator | a crowd member's look and type (seeded); a resident's card (traits → speech habits, mood, pronouns) | procedural (Genesis, ward seed) | ✔ |
| Story skeleton | theme, premise, mark, requester, who's involved | Morpheus sim | ✔ |
| Story arc | beats, nodes, roles, stances, branches and their activities | `Story.cpp` | ✔ |
| Line spec | listener, intent, facts, fill-ins, word limit | `Story.cpp`, `Voice.cpp` | ✔ |
| **Dialogue** | **the words** | **the language model** (or a template) | checked after |
| Checks | names, numbers, places, pronouns, stance, copies, role slips | `CheckLine`, `FitsStance` | reject → template |

The model can't change who someone is, what they know, what story they're in, or what Ren can do next. It only phrases the node it's given.

## 7. What each kind of NPC says, and who writes it

| Speaker | Line source | Model cost |
|---|---|---|
| Crowd | Barks per character type × mood × what the ward is going through (shortage, unrest, gossip from skeletons). Generated once per type, approved by Isaac, then shared. | none at runtime |
| Resident | The same type barks, plus recognising Ren and remembering what he did (templated from memories) | none, or a small per-resident set when there's spare time |
| Story NPC | Generated per node (`VOICE.md`); authored for the weak slots | the only real per-person cost |
| Named cast | Authored | none |

## 8. Voice prefetch by distance

Lines are still generated while Ren is away (`VOICE.md`), in this order:
1. The active story's nodes, nearest ward first.
2. Its likely next nodes: the wards its leads point to, and lift destinations.
3. The second-slot hook, or the warm-up story (mid and high tiers).
4. Per-type crowd and resident barks that aren't written yet.

## 9. Streaming flow

1. **A ward enters the loaded set:**
   - Morpheus reports who is in it this shift: story NPCs at their scene spots, and residents on their routines.
   - The crowd fills the rest, seeded by ward and day.
   - Barks are picked from the ward's current state.
2. **During play:** a meaningful interaction checks the promotion budget. If there's room, it promotes; if not, it logs an anonymous event.
3. **A ward leaves the loaded set:** the crowd is discarded, and residents carry on in the sim.
4. **Save:** Morpheus state holds residents, promotions, skeletons and the active story. The crowd needs nothing saved.

## 10. Tuning (all in `DA_Tuning`, all set by the hardware tier)

| Key | What it controls | Start |
|---|---|---|
| `ward_ring_width_m` | Width of each ward ring; wider means fewer wards | 2000 |
| `ward_outskirts_frac` | A ring segment is Outskirts below this share of the level's median building density per segment | 0.25 |
| `populated_wards_per_level` | Wards with residents and stories; the rest are crowd only | 4–8 |
| `crowd_density` | Extras per ward, scaled by each ward's `crowd_scale` | by tier |
| `residents_per_ward` | Real people tracked per ward | 15–25 |
| `promotions_per_ward_shift` | Crowd → resident promotions per ward per shift | 1–2 |
| `promotions_pool` | City-wide promotions available | by tier |
| `promotions_pool_refill` | Pool refilled per day | by tier |
| `resident_forget_days` | How long before an untouched resident can drop back to the crowd | by playtest |
| `story_active_max` | Full stories running at once | 1 / 2 / 3 |
| `story_cast_max` | Story NPCs across active stories | by tier |
| `story_witnesses_max` | Witnesses per story | 3 |
| `gossip_from_skeletons` | Simmering stories surface as gossip | on |
| `hook_generate_when_idle` | Generate hooks in advance when the model is idle (Unreal voice scheduler, not Morpheus) | on |

`board_from_skeletons` was dropped: a skeleton is a posted contract, so it's already on the board. `crowd_density` belongs to the Unreal crowd (Mass), not Morpheus.

## 11. Build order (when approved)

1. **Morpheus (built, 21 Dec 2026):**
   - wards under `District`;
   - residents per ward from the recipe;
   - `Promote` / `Demote` with budgets;
   - skeletons;
   - `story_active_max`;
   - tests for determinism and the caps.

   What's in the code:
   - `Wards.h` / `Wards.cpp`: `BuildWardGrid` makes wards from streamed buildings (ring, segment, band, type, outskirts, codes such as `FND-Q1-NE-CHEM_LABS-UP`). Until a level streams, `StandInCity` makes a stand-in set of buildings per level.
   - Residents settle in a populated ward that fits their job, near family. `Simulation::WardResidents` lists them.
   - `CrowdAt(ward, slot)` gives a crowd member (job, age, traits, look, scan label) from a fixed key, so the same spot gives the same person every time.
   - `Promote(ward, slot, why)` turns one into a resident, within the per-ward and city budgets. Forgotten promoted residents fade back to the crowd after `resident_forget_days` and come back the same if met again. (`Demote` became fading.)
   - Leads name the ward; the cold-trail local is someone Ren knows in that ward first.
   - Story slots (`story_active_max`, `story_cast_max`), skeletons (`Skeletons()`), and gossip barks (`GossipBarks`, templated, no model).
   - `morpheus_cli --wards` prints the wards per level.
   - Adding wards changes nothing else in the sim; it's tested.
2. **Text test (run, 21 Dec 2026):** run a season headless with scripted promotions, and check the storyboards pick known residents.

   `morpheus_season` plays a scripted Ren for a season. Each day he walks one ward (a crowd-only one every fifth day). He deals with three people from a small set of crowd spots in each of two shifts, talks to a resident, and takes a contract one day and closes it the next. It then checks the plan's promises and exits non-zero if one breaks. It runs under `ctest`. The full log for seed 7 is in `data/season_seed7.txt`.

   Seed 7, 90 days, 2 levels (Foundation and Undertrack, 12 populated wards):

   | Check | Result |
   |---|---|
   | Meaningful interactions | 540: 127 promoted, 148 met again, 264 refused |
   | Refused | crowd-only ward 108, ward budget 156, pool empty 0. Every refusal still reached the sim as an incident. |
   | Per-ward budget broken | never |
   | Faded, then came back | 1 faded, 1 came back as the same person |
   | Witnesses in 41 stories | 122, of whom 94 are people Ren knows |
   | Known witness left out for a stranger | 0 |
   | Cold trails | 17. In all 7 where Ren knew someone in the ward, that person was the local. |
   | Promoted people holding story parts | 72 |
   | Next-story order (people Ren knows first) | held in all 30 checks |
   | Replay | same seed and script give the same log and state hash |

   Across 8 seeds × 1, 2 and 5 levels × 120 days, no check broke. With 5 levels the route sometimes never returns to a faded person's spot, so the revive path is reported as a note, not a failure.

   **Bug found and fixed:** a promoted person who later became a mark and was taken in by Ren (captured, dead or fled) came back to the crowd as themselves when Ren met their old spot again. Now a stranger stands there instead; only a faded person comes back. A unit test covers it (`Promotion_TheDeadDontComeBack`).

   **For tuning (not changed, Isaac's call):**
   - The pool never ran dry. With the defaults the ward budget (1 per ward per shift) is the only real limit. A busy player promotes about 1.4 people a day; by day 90 about a third of the residents on the two levels are people Ren promoted.
   - So stories fill up with people Ren knows (94 of 122 witnesses). That's the intent, but it may be too much: the plan wanted promotion rare. Lowering `promotions_pool_refill` (4 → 1 or 2) would make the pool bite.
   - Fading is rare (1 in 90 days), because only wards over `residents_per_ward` (20) fade anyone. Promoted people mostly stay.
3. **Unreal prototype (written 27 Dec 2026, not yet compiled in Unreal):** one ward volume in the Foundation greybox, with Mass crowd and Smart Object routines, and one scan → promote swap.

   Built with plain actors instead of Mass and Smart Objects, because those are plugins (Tier 3). `AKCWardVolume` over an `AKCGreyboxStreet` becomes one ward and fills its streets with that ward's crowd. `KC.Ward.Interact` promotes the person in view, and Morpheus compiles into the game module with no new module. How to try it, what was checked, and the feasibility findings are in `Docs/WARDS_GREYBOX.md`.

   Two changes to Morpheus came out of it:
   - `WardAt` tells the game which ward a point is in.
   - The outskirts cut uses density (buildings per ground area), not buildings per ring segment. The streamer's thin edge (12% of lots out to the map edge) still gives no outskirts against the median, so the reference is Isaac's call (`Docs/WARDS_GREYBOX.md` finding 5).
4. **Bridge:**
   - load/unload hooks;
   - Morpheus queries;
   - the prefetch order.
5. **Barks:** per-type sets for the Foundation character types (for Isaac to approve).
6. **Measure:** frame time and model time per tier with the game running, then set the tier defaults.

## 12. Decisions so far (Isaac, 21 Dec 2026)

1. **Wards:** a postcode of rings around each level's centre, as in section 2. `Q1` is the first ring outside the core. Each ring is split by compass segment and named with its ward type and band (upper, mid or lower city). Past the last ring is the outskirts. Keep **4–8 populated wards per level** until testing.
2. **Leads** name the ward.
3. **The character mix** is generated (section 2.5).
4. **Showing a promotion:** as in section 4.5. Before promotion a scan shows a generic type ("dock hand, no record"), and that's also what any crowd member shows, in any ward. After promotion it shows their name, job, ward and one line they remember of Ren. Promoted people go in a **Known faces** list in the visor. There's no pop-up and no reward.
5. **Crowd barks** per character type are generated once, then approved.
6. **Ring width:** 2 km for now (`ward_ring_width_m`). Raise it to cut the number of wards.
7. **Outskirts cut-off:** set by the density of streamed buildings, not drawn by hand. It's relative to each level: below 25% of the level's median per segment (section 2.2).
8. **Centre point:** the geometric centre of each level map's bounds.
9. **Ward types:** the lists in section 2.6. Level design can override any single ward.
10. **NPC voice model per tier:** Qwen3-4B Q4 on mid and high tiers. On the low tier, Qwen3-1.7B Q8 writes only the narrow story slots, or templates are used. 1.7B Q4 is dropped. Re-measure with the game running.

## 13. Still open

Nothing in the ward plan is open. The only remaining step is to measure:
- frame time and model time per tier, with the game running, to set the tier defaults;
- `ward_outskirts_frac` and `ward_ring_width_m`, checked once a greybox level streams.
