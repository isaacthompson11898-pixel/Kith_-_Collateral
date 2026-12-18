# Kith & Collateral — Crew Status
Writer: the Producer only (Isaac may tick his own Needs rows). Starting state: **project created, nothing built** (17 Dec 2026).

## Milestones
| Milestone | Due | Status | Gate report |
|---|---|---|---|
| M0 Foundation | — | ⬜ planned (14 tickets, `orders/M0.md`), awaiting Isaac's go | — |
| M1 Vertical slice | — | ⬜ | — |
| M2 Systems | — | ⬜ | — |
| M3 Mid city | — | ⬜ | — |
| M4 Top of the city | — | ⬜ | — |
| M5 Polish and release | — | ⬜ | — |

## Needs (Isaac decides)
| ID | Question | Options / recommendation | Status |
|---|---|---|---|
| N1 | Which pack or file is the hover bike, and its licence? | Name the source; Art Lead records it before import | open |
| N2 | When does Ren get the bike? | Freightline Docks (recommended) or earlier via a bounty | open |
| N3 | How many planets after Mirethe, and does each have a debt-style hook? | Decide before M4 | open |
| N4 | Approve planet, organisation and character names (placeholders in the GDD) | Approve or rename | open |
| N5 | Upgrade to UE 5.9? | Stay on 5.8.3 until 5.9.1 ships and key Fab packs support it (Tier 3) | open |
| N6 | Planner inputs `gdd/GDD_Producer.md` and the agent GDDs (tech/design/art) don't exist, so M0 can't be planned. Where do the ticket format and M0 Done-when clauses come from? | A) Isaac adds the four GDD files with "by milestone" rows (recommended; matches the kit). B) Planner uses MASTER_GDD "Milestones and scope" + Sand & Deliver ticket format for M0 only (note: that section has no Done-when text yet, only a diagram caption) | closed 17 Dec: Isaac added `gdd/GDD_Producer.md` with by-milestone rows for all leads (f7b999f) |
| N7 | Tier 3: enable the plugins the Game Animation Sample and MetaHuman Crowd Sample need (Motion Matching / Pose Search, Chooser, Motion Warping, plus any M0-ART-01 lists), if not already on. Blocks M0-ART-02, M0-TECH-06 | Isaac enables them in the editor (or confirms they're on) after M0-ART-01 lists them; recommended: yes | open |
| N8 | Which Foundation kit: Monolith Megastructure or MEGASTRUCTURE: Fallen City? Add it plus Game Animation Sample and MetaHuman Crowd Sample to your Fab library. Blocks M0-ART-02 | Decide after M0-ART-01's licence audit; recommended: whichever is commercial-release OK and UE 5.8 compatible. Placeholder Ren = Game Animation Sample character unless you prefer Dean | open |

## Setup
- 17 Dec 2026: repo `G:\.GAME_DEV_\Unreal Projects\Kith_&_Collateral` (git + LFS), `KithCollateral.uproject` + C++ module, editor target builds on UE 5.8.3 (112 s). Linear P-ISA-2. Studio kit copied from Sand & Deliver with `kc-` agents.
