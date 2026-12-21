# CITY-BLADE-01 — Skyways and Landing Pads · validation

Run directly at Isaac's request ("Go, skip crew process for city work", 21 Dec 2026), not through lead contracts.

## CB01-ART-01 · Kit
- `art/staging/city_infrastructure/build_skyways_landing_pads.py` builds the kit headless in Blender, saves
  `skyways_landing_pads.blend` and runs the studio checker: **`BLENDER_VALIDATE: PASS (0 errors, 0 warnings)`**
  (`skyways_landing_pads.report.json`).
- Exports with `blender_export.py`'s FBX preset to `art/exports/city_infrastructure/skyways_landing_pads/`:
  `SM_Skyway_LandingPad` (20 × 20 m pad, rim, light strips, corner beacons), `SM_Skyway_LaneGate` (30 m × 14 m open
  frame, opening centred 7 m up), `SM_Skyway_Beacon`. Each has Body and Light slots and `UCX_` collision.
- No external asset: imported to `/Game/KC/Meshes/Skyways`, using Cyberpunk City's street-prop metal and neon
  materials (already in the project).
- Tool mismatch: `blender_export.py` only writes under `Art/Export/`, while this order names `art/exports/`, so the
  build script calls the same export settings itself.

## CB01-TECH-01 · Placement and traffic
- `AKCCityStreamer::BuildLaneGates`: a gate on each skyway lane (`SkywayLaneOffset` 15 m right of each main street's
  centre line, one per direction) every 500 m, at each lane height (the air-traffic sign heights: 60/100/160/250 m),
  never over the hand-built city. Rooftop pads on `PadShare` of composed buildings with a box roof wide enough and
  30 m of open sky above (own random roll, so the city layout is unchanged).
- `AKCTrafficDirector`: `SkywayShare` of vehicles fly `SkywayLoop`s, right-hand loops round 1–3 km blocks of main
  streets at a lane height, taking spacing, heights and lane offset from the streamer. Way in: lift off, climb to a
  clear cruising height, cross to above the lane, descend the open street. Every leg is swept first; otherwise the
  vehicle keeps its old altitude-band loop. `EvaluateLoop`, `GetFlyingCount`, `FindVehicleNear`, `MakePilotable`
  are unchanged (their tests pass).
- PIE (L_Proto_01): `KC traffic: 43 of 46 vehicles flying, 15 on skyway lanes`. Lane gates visible down the main
  streets: `reports/evidence/CITY-BLADE-01-pie.png`.
- Streaming / determinism: gates and pads are built per tile from tile coordinates and the world seed (no saved
  state); traffic vehicles are level actors, not streamed, so tiles unloading can't orphan them. Covered by
  `KithCollateral.Streamer.SkySigns` (672 gates on lanes at lane heights, 3,176 test pads all on clear roofs) and
  `KithCollateral.Traffic.Skyway` (every waypoint in a lane, right-hand, short legs).

## Results
| Check | Result |
|---|---|
| `py -3 tools/ue.py build` | SUCCEEDED |
| `py -3 tools/ue.py test` | 22 passed, 0 failed. The wrapper still reports FAILED: it treats engine startup noise (missing profiler DLLs) and the Narrative plugin's `FMapTileLayer::MapTileTexture` struct-init error as failures. Neither comes from this work. |

## Open
- **`DA_Tuning`**: it doesn't exist yet. The numbers live as settings on `AKCCityStreamer` and `AKCTrafficDirector`, like the rest of the city code. That breaks the L0 rule until a tuning asset exists.
- **Skyway share:** 15 of 43 vehicles. The rest keep high routes because nearby street blocks run into the hand-built core.
- **Pads are scenery:** traffic doesn't land on them yet.
