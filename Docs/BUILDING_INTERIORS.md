# Procedural building interiors
Status: greybox spike written, **never compiled or run in Unreal**. Next: refine this spec, then build it out.
Work is tracked as BLD tasks in Morpheus HQ (project GM-001). Each task is described in full below, because an HQ session only sees this repo.

## Goal
The player can enter any building. The interior is generated the first time they go in, from the building's exterior footprint. Buildings nobody enters cost nothing.

## Decided (Isaac, 23 Dec 2026)
1. **Every building can be entered.** Start with blank greybox spaces.
2. **Generated on entry**, from the exterior footprint, for that building only.
3. **An elevator and a staircase come first** in every building; corridors and rooms fill the rest of the floor.
4. **Structure is permanent.** Once generated, the layout, rooms, corridors and prop placements are saved and never change. The save grows with play, as in Minecraft.
5. **State resets.** Bodies, container contents and similar return to default if the player stays away for a set in-game time. The time is a tuning field; Isaac's range is 2 to 5 in-game days, starting at 3.
6. **The alarm is one on/off state per building.** It changes the lighting and locks the elevator, and does nothing else. Anything may call it. Triggers and clear conditions (timer, switch, everyone cleared out) are added one at a time.
7. The alarm stays on until every active trigger has cleared, and a reset clears it. Stairs stay usable during an alarm.
8. **The interior is part of the building** (Isaac, 24 Dec 2026). It is built in place, inside the real exterior, and the player walks in through the door. No separate streamed space and no door transition.
9. **The ground floor loads first** (Isaac, 25 Dec 2026). Only the ground floor is built as the player approaches. The floors above load once the player walks in.

Assumed, not confirmed by Isaac: bodies don't count as occupants for "everyone cleared out".

## What exists
| File | What it is |
|---|---|
| `Source/KithCollateral/KC/KCBuildingLayout.h/.cpp` | Generator and `Validate`. Plain data, no world, seeded by a footprint hash |
| `Source/KithCollateral/KC/KCBuildingShell.h/.cpp` | `AKCBuildingShell` builds the layout from cubes; `UKCBuildingSave` stores layouts by building id |
| `Source/KithCollateral/KC/Tests/KCBuildingTests.cpp` | Automation tests, `KithCollateral.Building.*` |
| `Source/KithCollateral/KC/KCStreetLayout.h/.cpp` | Lays out streets, junctions and plots from a district profile, see `Docs/DISTRICT_PROFILES.md` |
| `Source/KithCollateral/KC/KCFacade.h/.cpp` | Shopfronts and signs for a building's street side, see `Docs/DISTRICT_PROFILES.md` |
| `Source/KithCollateral/KC/KCGreyboxStreet.h/.cpp` | `AKCGreyboxStreet` builds that area from enterable shells |

**Evidence so far:** the generator alone was compiled with g++ against stand-in engine types and run on 5,224 footprints; all passed `Validate`. The street generator was run the same way: 200 areas, 19,903 buildings, no overlaps and nothing standing in a street; the interiors of the first 60 areas were all valid. Both actors also compile and run against small stand-ins for the engine classes, which checks their logic but not the real Unreal API. The save and the Unreal tests have only been read through.

## Known gaps
- **The elevator is not a shaft yet.** `BuildGeometry` puts a floor slab in the elevator cell on every storey, and there is no car.
- **It builds at BeginPlay in one blocking call**, not on entry.
- **One street door only.** The plan asked for at least two exits. `Validate` does not check this.
- **Tiny buildings have no elevator or stairs**, which departs from decision 3. The core now needs about 4.4 × 8.8 m, so a real 4.7 m wide Hong Kong tenement gets both.
- **Corridors waste space:** some run along outer walls, some lead past one room, and a few dead-end.
- **The exterior is ignored.** The shell builds its own outer walls and roof; it does not open or fit inside a real building mesh yet.
- **Slanted walls become steps**, because the floor is a square grid. The interior can be noticeably smaller than the exterior.
- **A changed footprint replaces the saved layout**, which departs from decision 4 if a building is edited after release.
- **The fallback building id is the actor's name**, which is not a safe save key.
- **Tunables sit on the actor.** The project rule is `DA_Tuning`.
- **No state reset, alarm, props, windows or navmesh.**

## Open questions for BLD-01
Recommend an answer to each, with a reason. Isaac decides.
1. Must tiny buildings have an elevator and stairs, or is a single room acceptable? What about one-storey buildings that could fit a core?
2. How does each city kit's exterior open up? Building in place needs a real doorway in the mesh and its collision, a hollow inside, and floors that line up with the outside windows. Check whether the kit buildings are hollow or solid, and recommend how to cut the door and handle windows.
3. Where do footprints come from for the third-party city kits: mesh bounds, a slice through the mesh, or an authored volume?
4. What is the stable building id? Streamed buildings already carry a ward code (`FND-Q2-NE-MARKET-LOW`), which could be its prefix.
5. When a shipped building's exterior changes, do we keep the saved layout, or replace it?
6. How many exits, and does a roof exit count?
7. Should ward type (market, clinic, housing stack) and city level shape the room mix?
8. How large may the save get? Measure bytes per building and decide on a compact format.

## Rules for every task
- Follow `Agents/kith-collateral-crew/knowledge/L1/technical.md`: rules in C++, `KC` prefix, tunables in `DA_Tuning`, one automation test per pure rule.
- Bump `FKCBuildingGenerator::GeneratorVersion` if an existing footprint would produce a different layout.
- Project settings, plugins and save format are Tier 3: ask Isaac first.
- **Say what was not run.** A session that cannot run shell commands cannot compile. It must say so, and its code is unverified until a build passes on the PC.

## Tasks
### Refine
**BLD-01 Refine the spec.** Read-only design review. Answer the eight open questions, challenge the task list, and flag anything in the decisions that will not work in play.
*Done when:* every question has a recommendation and reason, and Isaac's answers are written into this file.

**BLD-02 Compile and test the spike.** Needs the PC with Unreal and a session that can run commands. Editor closed: `python tools/ue.py build`, then `python tools/ue.py test`, from `Agents/kith-collateral-crew`. Fix what fails. Then place an `AKCBuildingShell` in a test map and walk it, and do the same with an `AKCGreyboxStreet`. Check the narrow stairs are comfortable: each flight is about 1 m wide.
*Done when:* the log shows `BUILD: SUCCEEDED`, the `KithCollateral.Building.*` tests pass, the player climbs from the street door to the top floor, and a second Play logs `loaded from save`.

### Build
**BLD-03 Better floor plans.** Needs 01, 02. Remove wasted corridors and add the agreed number of exits, with a `Validate` rule for them.
*Done when:* the sweep test passes, corridor share of floor area is measured before and after, and Isaac approves sample plans.

**BLD-04 Generate on entry.** Needs 01, 02. Load in stages:
- **Approach:** work out the whole layout (data only), then build the ground floor's geometry.
- **Walk in:** save the layout, then build the floors above one at a time, nearest first, spread over frames. Saving here, not on approach, keeps buildings the player only walked past out of the save.
- **Stairs and elevator:** the next floor up must be finished before the player can reach it. Elevator doors open only on a finished floor.
- **Entry from above** (roof, grapple, jump pack), if BLD-01 allows it: build the floor being entered first, then its neighbours.

Build in place inside the exterior. The player walks in and out with no transition. Open the doorway in the exterior mesh and its collision, and decide when an interior is unloaded again after the player leaves.
*Done when:* the player walks from street to interior and back without a cut, walking past a building builds at most its ground floor and saves nothing, the player can never reach an unfinished floor, nothing pokes through the exterior, and the worst frame cost on entry is measured and inside the agreed budget.

**BLD-05 Real footprints.** Needs 01, 02. Get outline, height, door and stable id from buildings in the Foundation kit.
*Done when:* at least ten different real buildings are enterable, and their interiors stay inside their exteriors.

**BLD-06 State and reset.** Needs 04. Store state separately from structure, stamped with the in-game time the player left; reset on re-entry once the window has passed.
*Done when:* tests cover returning before, at and after the window, and structure is identical in all three.

**BLD-07 Building alarm.** Needs 06. One function to raise or clear the alarm by trigger, with subscribers for lighting and the elevator lock. Ship one trigger and one clear rule only.
*Done when:* tests show two triggers keep it on until both clear, a reset clears it, and other buildings are unaffected.

**BLD-08 Working elevator.** Needs 07. Open the shaft, add a car and floor selection, and lock it during that building's alarm.
*Done when:* the car serves every floor, locks and unlocks with the alarm, and never traps the player.

**BLD-09 Navmesh and performance gate.** Needs 03, 05, 08. Runtime navmesh is a project setting, so ask Isaac first.
*Done when:* an AI walks from the street door to a top-floor room, and frame time, build time and save size are recorded on the target PC.
