# Morpheus in Kith & Collateral — plan

21 Dec 2026 · status: headless core v0 built and tested; not wired into Unreal yet.

## 1. What Morpheus is for in this game

Kith & Collateral's verb is the hunt: read the crowd, chase, capture, deliver. Morpheus doesn't add a second game on top. **It is the machine that produces the marks.** Every street bounty, skip trace, hidden warrant and organisation contract on Ren's board is a real person who did something, for a reason, inside a city that keeps running whether Ren acts or not.

So the generic Morpheus idea ("author the conditions, not the story") lands here as:

- **Authored spine.** The five story contracts, the named cast, the debt and the climb stay hand-written. Morpheus never touches them (Pillar 4, and the cut list's "never cut").
- **Emergent board.** Everything else on the board comes out of the simulation: who stole, who defaulted, who broke the purifier, who is fighting over which level. This replaces hand-authoring dozens of street bounties per level. It doesn't add to that work.
- **Consequences that stay.** Whoever Ren takes, kills or lets go has family, friends, a faction and witnesses. Rumours (sometimes wrong) spread Ren's reputation; grudges produce people who come for Ren. Standing moves.

## 2. How the Morpheus architecture maps onto Kith & Collateral

| Morpheus engine | In Kith & Collateral | v0 (this commit) |
| --- | --- | --- |
| World simulation | Mirethe's five city levels, bottom to top; time in shifts | Done |
| Population (Genesis) | ~60 simulated people per level plus 4,000 statistical people who only consume goods; newcomers replace those who leave | Done |
| Persona | Six-trait genome, needs (hunger, debt), grievance, memories, the GDD's description fragments as appearance | Done |
| Economy | Food, water, medicine, parts, chems per level; a water purifier per level; prices; trade and hoarding; Ledger debt | Done |
| Relationship | Family, friends, colleagues, rivals, obligation; affinity; grudges | Done |
| Faction | The six authored organisations, plus factions that form from shared grievances, split, change leaders, fight over territory, sabotage and collapse | Done |
| Conflict | Theft, assault, murder, sabotage, territorial disputes | Done |
| World event engine | Detects shortages, unrest, defaults, leaderless factions and disputes, and links each event to its cause (storylines) | Done |
| Quest generator | Events become contract candidates (street, hidden warrant, skip trace, organisation, succession, saboteur) | Done |
| Validation | Checks every candidate against the rules before it can be shown (see README) | Done |
| Narrative director | Profiles weight conflict, economy, social, exploration and intensity; tension pacing; boosts ongoing storylines; board caps per level | Done (basic) |
| Rumour and reputation | Witnesses seed rumours; retelling loses fidelity; people with a grudge distort stories about Ren; per-person and per-level opinion | Done |
| Leads (Locate phase) | Sightings of the mark held by people in the crowd, possibly stale or wrong | Done |
| Encounters | People who swore vengeance on Ren | Done (data only) |
| Persistence | Notable flag on everyone who matters; state hash | Partial: no save format yet |
| AI dialogue ("Voice") | Text templates now; a model only rephrases later | Templates only (see decision D2) |
| Simulation LOD | Statistical background population | Partial |

## 3. Rules taken from the GDD, L0 and the review synthesis

- **No clock on Ren** (synthesis issue 1, which all six reviewers raised). The world advances when the game calls `AdvanceShift`: after a contract closes, on a lift or transit ride, or when Ren rests. It never advances in real time. Accepted contracts are frozen. Rivals and expiry only touch contracts Ren hasn't taken, so the world keeps its own momentum without punishing slow, careful play (Pillar 3).
- **Pay rules.** The GDD street and organisation pay ranges for each level are tuning keys. Dead pays `dead_pay_frac` (50%). Escapes return an escape fee for the game to charge (25%), and the mark comes back one tier harder with a new look. A bribe pays the bribe and costs Ledger Standing.
- **Story marks.** The named cast is protected (synthesis quick win 1). Generated contracts can be marked `aliveOnly`; story contracts stay authored.
- **Fairness.** Every brief carries at least one shape fragment, and at least `min_decoys` people in the crowd match part of the description.
- **The bottom is busy.** Per-level lawlessness (`lawless_1..5`) keeps the Foundation and Undertrack boards crowded with cheap marks. Upper levels get fewer, richer, faction-driven contracts. A test enforces this.
- **No Enforcers below the Docks**, the Ledger holds every debt, the Hand and Cartel steal for a living.

## 4. What the headless runs show

Seed 11, 120 days, a stand-in Ren on the bottom two levels (`morpheus_cli --seed 11 --days 120 --play --levels 2`). Nothing below was scripted:

```
day 27  The water purifier in Foundation breaks down.
day 37  Foundation runs short of water; the price is up 500%.
day 39  Eno Dunmar, a merchant in Foundation, pulls water off the market to sell later.
day 39  Lusa Gorholm, a merchant in Foundation, pulls water off the market to sell later.
day 41  Anger is rising in Foundation.
day 42  Jun Veyett founds Foundation Price Watch in Foundation.
day 43  Lusa Harwell founds Foundation Water Commons in Foundation.
day 48  The board posts a contract on Lusa Gorholm in Foundation: 330 credits.   (requested by the Water Commons)
day 52  Ren brings in Lusa Gorholm.
day 59  The water purifier in Foundation runs again.
day 63  The water shortage in Foundation eases.
day 63  Foundation Price Watch falls apart.
day 79  Foundation Water Commons falls apart.
```

Lusa Gorholm already had two theft contracts on the board earlier in the run; both expired untaken. The hoarding contract came from the citizens' group, paid out of its members' dues.

The director profiles (`--profile kith|sandbox|war|cosy`) change which contracts surface and how often, not what happens in the world. That is deliberate: the director steers emphasis, never outcomes.

Other seeds produce Cartel sabotage of a rival level's purifier, which leads to a saboteur contract. Citizen groups fight Meridian Holdings for Glasswater territory, which produces organisation contracts on lieutenants and a run of street violence. Succession fights follow a captured leader, and rival hunters (Corvin Ash) take contracts Ren left on the board.

**Balancing took six passes to reach this.** The first build had an economy so generous that nothing happened. The next starved every level permanently. A units bug let one merchant empty a level's chems. Agitators kept grievances alive after the cause was gone, and dead factions kept splitting ("Free Free Free Water Commons"). Each fix is in the code and pinned by a test. This is the risk the original concept named ("designing systems that consistently produce interesting outcomes"), and the reason the CLI and tests exist: tuning happens here, in milliseconds per world-year, not in PIE.

## 5. Decisions for Isaac

The studio rules make these Isaac's (Tier 2 or 3). They are written as Needs rows for the Producer to copy into `STATUS.md`. Nothing below has been acted on.

| ID | Question | Options and recommendation |
| --- | --- | --- |
| D1 | **Scope.** The review board already called the GDD over-scoped (synthesis issue 4). Is Morpheus in? | **Recommended:** yes, but as the content source for the board, not an extra system. It replaces hand-authored street bounties from M2. M1 stays the fun test with hand-placed bounties that use the same contract fields, so M1's verdict isn't contaminated. Alternative: defer Morpheus to after release. |
| D2 | **Generated text vs "Isaac approves every line of dialogue and every bounty brief"** (L0). | **Recommended:** approve *templates* and the fragment vocabulary, not instances. A brief is a template filled from validated fields, so every possible output is reviewable. A local language model (the "Voice" layer) only ships if it is limited to rephrasing approved templates and produces an approved pool offline through the content pipeline. Otherwise it is cut. Needs an L0 amendment either way. |
| D3 | **Time model.** | **Recommended:** activity-driven shifts as built (4 per day, advanced by contract close, lift ride and rest). This also closes synthesis issue 1, because no real-time clock exists anywhere. |
| D4 | **Save format** (Tier 3). | **Recommended:** serialise the full world state (notables in full, the rest regenerated from seed). "Seed + action log" replay works in-process, but floating-point library differences between MSVC and gcc make cross-build replay unsafe. |
| D5 | **Where the code lives in Unreal** (Tier 3 if it adds a module). | **Recommended:** a separate runtime module `KithCollateralSim` that compiles `Morpheus/src`, plus a thin `UKCWorldSimSubsystem` in the game module. Adding a module edits `.uproject` and the Build.cs files. Alternative with no Tier 3: move the sources under `Source/KithCollateral/Sim/` and point the CMake build there. |
| D6 | **Generated names.** Emergent factions get names like "Undertrack Water Commons" and "Veyett's Water Commons"; people get original syllable names. | Fold into N4 (names are placeholders). Approve the vocabulary lists, not each name. |
| D7 | **How much an ignored crisis matters to the climb.** | **Recommended for v1:** consequences stay local (prices, contracts, factions, reputation). Levels don't decline or lock. Revisit after M3 playtests. |

## 6. Plan by milestone

The order follows the original Morpheus roadmap: simulation before dialogue, text templates before any model. It is fitted to the existing milestones, so M1 still decides whether the hunt is fun.

| When | Work | Done when |
| --- | --- | --- |
| **Now (done)** | Headless core: population, economy, relationships, factions, events, contract generation and validation, director, rumours, leads, CLI, 22 tests | `morpheus_tests` green; storylines like §4 appear across seeds |
| **M1 (paper, no editor)** | Align the M1 content schema (design row "Bounty data model brief") with `morpheus::Bounty`: type, mark, requester, fragments, pay alive/dead, bribe, offence, effect, origin and thread. M1's hand-placed bounties use those fields. Move the `shortcut:` tables (job mix, self-sufficiency, fragments, wages) into JSON → DataTables. | M1 schema v1 locked with the Morpheus fields; DataTables build |
| **M2 (Systems)** | `UKCWorldSimSubsystem` (game-instance subsystem) owns one `Simulation`. `Tuning` is filled from `DA_Tuning`. The board UI reads `Board(unlockedLevels)`. Accept and Resolve feed credits, Standing and Heat. A posted mark spawns as a full actor whose appearance comes from its fragments, with decoys drawn from personas who match part of the description. `AdvanceShift` runs on contract close, lift and rest. Save and load the world (D4). `KC.World.Dump` and `KC.World.Advance <days>` console commands. Port the rule tests as `KithCollateral.WorldSim.*` automation tests. | M2 Done-when plus: a board entry in PIE is a simulated person; closing it changes the world (`KC.World.Dump` shows it); save/load round-trips |
| **M3 (Mid city)** | Leads feed the Locate phase (witness dialogue and visor hints, with stale or wrong leads). Encounters become ambushes by people with a grudge. Organisation contracts from faction disputes run through the ghost/loud missions. Story contracts 1–3 can reference live world state, for example Crane's Union in a territory dispute. | A playtester can name a contract that exists because of something they did earlier |
| **M4 (Top of the city)** | Director profile and pacing pass. A chronicle screen (Ren's "file" on the city) so players can see causes. | Director tuning signed off by Isaac (Tier 2: pace numbers) |
| **M5 (Polish)** | Profiling at target spec; LOD for faraway levels (tick less often). Only if D2 allows: offline model-generated brief variants for Isaac to approve. | Sim cost under 1 ms per shift on target PC |

### Unreal integration sketch (M2)

```cpp
// Source/KithCollateral/KC/KCWorldSimSubsystem.h (sketch; not compiled yet)
UCLASS()
class KITHCOLLATERAL_API UKCWorldSimSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    void StartNewWorld(int64 Seed);                        // fills morpheus::Tuning from UKCTuning (DA_Tuning)
    UFUNCTION(BlueprintCallable) void AdvanceShift();      // contract closed, lift ride, rest. Never on Tick
    UFUNCTION(BlueprintPure) TArray<FKCBountyView> GetBoard(int32 UnlockedLevels) const;
    UFUNCTION(BlueprintCallable) bool AcceptBounty(int32 Id);
    UFUNCTION(BlueprintCallable) FKCResolveResult ResolveBounty(int32 Id, EKCOutcome Outcome, bool bLoud);
    UFUNCTION(BlueprintPure) TArray<FKCLeadView> GetLeads(int32 Id) const;
private:
    TUniquePtr<morpheus::Simulation> Sim;                  // rules stay in C++; Blueprints only read views
};
```

Rule logic stays in the core (L1: no pay, debt, Heat or Standing rules in Blueprint). The subsystem converts between `morpheus::` structs and `USTRUCT` views.

## 7. Risks

| Risk | Mitigation |
| --- | --- |
| Emergence that is technically correct but boring or illegible | Storyline threads on every event; contracts carry `offence` and `worldEffect`; a chronicle screen in M4; the director boosts ongoing storylines |
| Balance drift as systems are added | Tuning in one list; CLI runs many seeds in seconds; tests assert outcomes (busy bottom, stable population, crises end) rather than exact numbers |
| Cross-compiler divergence | Own RNG, ordered containers, no fast-math; saves store state, not replays (D4) |
| Scope creep onto M1 | M1 doesn't depend on Morpheus. The only M1 work is schema alignment, done on paper |
| Generated text vs approval rule | D2: approve templates and vocabulary, not instances |
| Performance at scale | 365 people × 1 year ≈ 0.5 s now. Level LOD and statistical people are the scaling path |

## 8. Next steps (in order)

1. Isaac decides D1–D3. They gate everything else.
2. Move the `shortcut:` content tables to JSON under the content pipeline.
3. Make the debt ledger interact with Ren's own debt (the Ledger as one economy), if D1 is yes.
4. Write the world save format behind D4.
5. Write the UE subsystem and its automation tests at M2 planning, through the normal ticket and contract flow.
