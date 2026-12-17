# GDD — Producer (milestones, tickets, gate)
Slice of `MASTER_GDD.md` for the Producer and `kc-planner`. It also carries each lead's **by-milestone rows** (there are no separate per-lead GDDs in Kith & Collateral). Isaac owns this file.

## Milestones and their definition of done
Dates are set by Isaac when a milestone is planned. Never move a date without him.

| Milestone | Done when (Isaac can do or see this) |
|---|---|
| M0 Foundation | In PIE, a placeholder Ren walks, sprints, vaults and climbs through a greybox Foundation test street; `python tools/ue.py build` and `test` are green; `KC.Dump` prints the game state; the decision ledger holds the GDD's locked decisions; `contracts/ASSETS.md` lists every imported pack with its licence |
| M1 Vertical slice | One street bounty plays end to end in the Foundation: take it from the board → locate → scan out a decoy → chase → capture → deliver at the lockup → credits and debt update on the HUD; content schema v1 locked |
| M2 Systems | One organisation contract can be finished ghosted or loud; debt tranche 1 can be paid and opens The Undertrack; Heat, gear tiers and save/load work |
| M3 Mid city | Freightline Docks and Halo Row playable; tranche 3 paid in play; a hover-bike chase works; story contracts 1–3 |
| M4 Top of the city | Glasswater Exchange and the skyport; story contracts 4–5; debt cleared; the ship flies off Mirethe |
| M5 Polish and release | 60 fps on the target PC spec; no blocking bugs; release build |

## By-milestone rows (per lead)
The planner turns each row into one or more tickets for that lead. A row may be DEFERRED only with a reason in the coverage table.

### M0
| Lead | Row |
|---|---|
| tech | C++ skeleton: `AKCGameMode`, `AKCCharacter`, `UKCTuning` + `DA_Tuning`, `KC.Dump`, automation test harness (`KithCollateral.*`), `contracts/API.md` v0 |
| tech | Hunter movement on the Game Animation Sample traversal set (walk, sprint, vault, mantle, climb) on the placeholder character |
| tech | Verify the editor's Unreal MCP server on port 8010 and record its tool list in `knowledge/records/systems/unreal_mcp.yaml` |
| tech | Rewrite the two kit self-tests that still use Sand & Deliver fixtures (`tools/tests/test_studio.py`: voice tags, round trip) so `py -3 -m pytest tools/tests` passes |
| tech | Performance baseline: record the target PC spec and an empty-greybox frame time in `knowledge/records/systems/perf_baseline.yaml` |
| design | Seed the decision ledger (`DEC-0001…`) from MASTER_GDD "Decisions"; character and location records for the cast and the six city levels (names marked placeholder until N4) |
| design | Foundation greybox requirements: a `location/foundation` record with a vault/climb test street (critical path, must-have traversal beats) for the Level Builder |
| design | Bounty data model brief for M1: fields a bounty, mark and description fragment need (feeds the M1 schema ticket) |
| art | Licence audit + `contracts/ASSETS.md` rows for the M0/M1 packs: Game Animation Sample, MetaHuman Crowd Sample, one Foundation kit (Monolith Megastructure or MEGASTRUCTURE: Fallen City) |
| art | Import the M0 packs into `/Game/Art/Incoming/` and a placeholder Ren (Game Animation Sample character or the Dean MetaHuman) |

### M1 and later
Added by Isaac when M0 is GO (`Rerun`/`Plan M1`). Until then, plan nothing beyond M0.

## Work order (start of a milestone)
Write `orders/<M>.md`: tickets in run order (dependencies first: schema before content before import; code before editor work). Each ticket:
```
### <M>-<LEAD>-<nn> · <title>
Owner: tech | design | art
Goal: one sentence a player-facing person would understand
Inputs: exact files
Outputs: exact paths (crew paths, or under the project root from config.md)
Done when: a check that can be verified (file exists + validator passes, test name, or an in-game action)
Decisions: DEC-xxxx (or none)
```
Rules:
- Work only from the milestone table and by-milestone rows above.
- A ticket must be finishable by one lead's contracts in one session. Split anything bigger.
- Tickets carry every fact their lead needs; never point a lead at a MASTER_GDD section without quoting it.
- Anything that needs a plugin, project setting, engine change or `.uproject` edit is **Tier 3**: a Needs row for Isaac, never a ticket. For M0 that includes the Game Animation Sample's plugins (Motion Matching / Pose Search, Chooser, Motion Warping) if they are not already enabled.
- Open decisions in `STATUS.md` that block a ticket stay Needs rows; plan around them.

## Coverage table (end of every order)
Every Done-when clause and every by-milestone row for the milestone → ticket ID, or DEFERRED (reason).

## Gate (end of a milestone)
Per `CLAUDE.md` step 4: `python tools/gate.py --milestone <M>`, then `kc-qa-reviewer` judges the Done-when above. Verdict GO / NO-GO with carry-over.

## Cut order (proposal, needs Isaac's yes before use)
Later planets → hidden warrants → rival hunters → Hand's-craft memory scenes → bike chases (keep the bike for travel) → one organisation per level. **Never cut:** the hunt (identify, chase, capture), the debt climb, the five story contracts, leaving Mirethe by ship.

## Live-mode rhythm (one PC, one editor)
C++ contracts and `ue.py build/test` need the editor **closed**; Unreal MCP work needs it **open**. Batch tickets so the editor opens and closes as few times as possible.
