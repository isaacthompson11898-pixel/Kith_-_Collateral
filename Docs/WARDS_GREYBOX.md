# Wards in the greybox
Status: first Unreal pass written on 27 Dec 2026, **never compiled or run in Unreal**. It's Morpheus build order step 3 (`Morpheus/STREAMING.md` section 11): one ward volume in the Foundation greybox, with a crowd and one scan → promote swap.

## What exists
| File | What it is |
|---|---|
| `Source/KithCollateral/KC/KCMorpheusSources.cpp` | Compiles `Morpheus/src` into the game module. No new module and no `.uproject` change |
| `Source/KithCollateral/KC/KCWardLogic.h/.cpp` | The rules the Unreal side adds, with no engine types: axes and units, which ward a volume is, what the visor shows, where each crowd slot stands |
| `Source/KithCollateral/KC/KCWorldSimSubsystem.h/.cpp` | `UKCWorldSimSubsystem` owns the Morpheus world and gives Blueprint-readable views: wards, crowd readouts, `Interact`, Known faces |
| `Source/KithCollateral/KC/KCWardVolume.h/.cpp` | `AKCWardVolume`: placed over a greybox area, it becomes one ward and fills its streets with that ward's crowd |
| `Source/KithCollateral/KC/KCCrowdAgent.h/.cpp` | `AKCCrowdAgent`: one person in the crowd. Walks between street points, pauses, and shows a label once scanned |
| `Source/KithCollateral/KC/Tests/KCWardTests.cpp` | Automation tests, `KithCollateral.Ward.*` |
| `Morpheus/src/Wards.cpp` | New: `WardAt` (which ward a point is in), and the outskirts cut now uses density (see findings) |

## Trying it in Unreal
1. Place an `AKCGreyboxStreet`, then an `AKCWardVolume` with its pivot on the street, over the middle of the street area. Its default box covers the default street.
2. Leave `WardCode` empty to get the Foundation's busiest populated ward, or pick one from `KC.Ward.List 0`.
3. Press Play. The log says which ward the volume is and how many of its crowd were placed. People only stand where there is open sky overhead, so they stay out of the buildings.
4. Look at someone within 15 m and type `KC.Ward.Interact` (or `KC.Ward.Interact helped`, `questioned`, `violence`, `witnessed`).
   - Promoted: the label turns gold and shows their name, job, ward and the line they remember of Ren.
   - Refused (`ward_budget`, `pool_empty`, `crowd_only_ward`): they stay in the crowd and their label shows the generic scan, such as "miner, no record". The world still hears about it.
5. Other commands: `KC.Ward.Where`, `KC.Ward.Known`, `KC.World.Advance 12` (promoted people Ren leaves alone fade back into the crowd), `KC.World.New 7`.
6. Stop and Play again: the same spots hold the same people, and anyone promoted still shows as a known face (in this session only; there is no save yet).

## What was checked, and how
Unreal is not installed where this was written, so nothing here ran inside the engine.
- **Morpheus inside Unreal:** all of `Morpheus/src` compiled as one file the way Unreal's unity build would, with Unreal's macros (`check`, `PI`, `TEXT`...) already defined, no exceptions, no RTTI, and `-Wshadow-all -Wundef -Werror`, under clang and gcc. The full Morpheus test suite passes on that build, and a 120-day world gives the same state hash as the normal build.
- **The ward logic and the Unreal tests:** `KCWardLogic.cpp` and `KCWardTests.cpp` were built with clang and gcc against a stand-in for Unreal's test macros, and all 4 tests pass (23 checks).
- **A scripted play outside Unreal (27 Dec 2026):** the real subsystem, volume, crowd agent and console commands, compiled with clang and gcc against a small stand-in engine (`Tools/WardStandIn/`), over a fake greybox street. The street has two rows of solid buildings, a cross street, back lanes and a hanging sign. All 132 checks pass:
  - 56 of 60 crowd slots find a street spot, and nobody stands inside a building or on the sign;
  - loading the area again gives the same people in the same spots;
  - over a minute, 54 of 56 walk somewhere (18 m on average), and nobody walks into a building;
  - `KC.Ward.Interact helped` promotes the person in view, with name, job, ward, memory and a gold label;
  - a second promotion in the same ward and shift is refused, but still shows the scan;
  - the promoted person is a known face when the area loads again, and `KC.Ward.Where`, `Known`, `List` and `Advance` work.
- **The play found two bugs, now fixed:**
  - People could stand inside a solid building taller than the volume's box, because a trace that starts inside a solid doesn't hit it. An overlap test at the spot now catches that. The greybox shells are hollow, so they'd have escaped it; solid city meshes wouldn't.
  - Walking barely worked: a straight line to a random point in the block nearly always hit a building. Agents now pick a point within `WalkRange` that they can reach in a straight line.
- **Rerun all of it** with `Tools/WardStandIn/run.sh` (clang++ or g++).
- **Not checked:** the real Unreal API. The stand-in follows our reading of it, so a wrong function name or signature would still only show up in Unreal. MSVC is not checked, nor whether Unreal's MSVC float settings change Morpheus's results; Morpheus/PLAN.md D4 already plans saves of state, not replays.

## Feasibility findings
1. **Morpheus fits in the game module as it is.** Compiling the sources in place avoids the new module that PLAN.md D5 would need Isaac for, and keeps one copy of the code. The CMake build stays the fast loop for rule changes.
2. **A full city's ward grid is cheap.** The grid was built from a streamer-sized city: about 379,000 buildings across 60 km, thinning out like `AKCCityStreamer`'s falloff. It took about 40 ms, once per level load, and gave 419 wards at 2 km rings. Finding which ward a point is in takes under half a microsecond.
3. **The streamer can supply the buildings without loading them.** Its lots come from tile coordinates and the seed, so the whole level can be counted at load without spawning anything. The count would ignore the hand-built blockouts and the deck clearance (those need world traces), so it runs a little high there. This isn't wired yet: the streamer is on `claude/funny-margulis-3dd25c` and not merged into `main`.
4. **The outskirts rule counted buildings, not density; fixed.** An outer ring segment covers much more ground than an inner one (ring 15's is 31 times ring 1's), so a thin edge still held enough buildings to count as city. The grid now divides by each segment's ground, clipped to the level's bounds. The headless season results are unchanged.
5. **With the streamer's edge, the median rule still makes no outskirts.** The streamer keeps 12% of lots built all the way to the playable edge, so most ring segments are that thin edge, and nothing falls below 25% of the median. Options, for Isaac:
   - **(a)** Measure against the core's density instead of the median. The outskirts would then start at about 14 km, close to where the streamer has faded (18 km). Recommended.
   - **(b)** Raise `ward_outskirts_frac`. In the test this jumped from no outskirts (0.5) to almost everything outskirts (2.0), so it's touchy.
   - **(c)** Let the streamer thin out to almost nothing at the edge (`EdgeDensity`).
6. **Ward count.** At 2 km a streamed Foundation has over 400 wards, which is fine for the engine. 3 km rings give about 270. Only 6 are populated either way.
7. **One greybox street is one ward.** The 110 × 100 m street is a tiny part of a 2 km ring segment, so the grid would put it all in one ward. That's why the volume names its ward instead.
8. **Crowds.** 30 to 60 plain actors per volume is fine for a greybox. Mass crowds and Smart Object routines are engine plugins, which need Isaac's yes (Tier 3). Nothing here enables a plugin.
9. **Building interiors can use the ward code.** BLD-01 question 4 asks for a stable building id; `GetWardAt` gives the ward code a building stands in, which could be its prefix.

## Known gaps
- Agents walk short straight lines to points they can see, and stop when something blocks them. There's no navmesh (a project setting, Tier 3) and no routines beyond walking and pausing.
- The scan is a console command, not the visor, and the label floats over the head.
- The world starts from seed 7 on first use and isn't saved (PLAN.md D4).
- Tunables (`BaseCrowd`, `MaxCrowd`, walk speed, pauses) sit on the actors until `UKCTuning` exists. Morpheus's own tunables are still its defaults, not `DA_Tuning`.
- `AKCGreyboxStreet` on `main` is the older one-street version. The newer neighbourhood version on `claude/awesome-johnson-14k1vl` should work the same, because the volume only looks for ground with open sky.

## Next
1. **WRD-01 Compile and walk it** (needs the PC). Editor closed: `python tools/ue.py build`, then `python tools/ue.py test`, from `Agents/kith-collateral-crew`. Fix what fails. Then place a street and a volume, and run through "Trying it in Unreal" above.
   *Done when:* `BUILD: SUCCEEDED`, the `KithCollateral.Ward.*` tests pass, the crowd stands in the street and not in buildings, and a scan promotes someone who still shows as known after Stop and Play.
2. **WRD-02 Outskirts reference**, once Isaac picks an option from finding 5.
3. **WRD-03 Buildings from the streamer**, after the streamer merges: count its lots at level load and call `UseWardGrid` with the level's real wards.
4. **WRD-04 Mass crowd and Smart Objects**, if Isaac approves the plugins.
