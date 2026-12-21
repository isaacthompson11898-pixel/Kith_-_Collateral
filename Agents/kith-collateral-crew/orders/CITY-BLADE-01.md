# CITY-BLADE-01 — Skyways and Landing Pads

Standalone continuation of the realistic sci-fi city infrastructure slice. M0 and STATUS remain unchanged.

### CB01-ART-01 · Make the procedural skyway and landing-pad kit
Owner: art
Goal: Create a small procedural kit that gives the existing city a skyway connection and landing-pad space.
Inputs: `prompts/city-infrastructure-session.md`; `knowledge/L0.md`
Outputs: `art/staging/city_infrastructure/skyways_landing_pads.blend`; `art/exports/city_infrastructure/skyways_landing_pads/`; `contracts/ASSETS.md` (only if an external asset is selected)
Done when: The staging file and validated exports provide the kit for city placement. No external asset is required; if one is proposed, record its commercial-release licence in `contracts/ASSETS.md` before import.
Decisions: none

### CB01-TECH-01 · Place the skyways and pads and wire city traffic
Owner: tech
Goal: Place and use the kit in the existing city, route skyway traffic through `KCTrafficDirector`, and preserve streaming and deterministic generation.
Inputs: `prompts/city-infrastructure-session.md`; `knowledge/L0.md`; `art/exports/city_infrastructure/skyways_landing_pads/`; `Source/KithCollateral/KC/KCTrafficDirector.h`; `Source/KithCollateral/KC/KCTrafficDirector.cpp`; `Source/KithCollateral/KC/Tests/KCTrafficTests.cpp`
Outputs: `Source/KithCollateral/KC/KCTrafficDirector.cpp`; `Source/KithCollateral/KC/KCTrafficDirector.h` (only if required); `Source/KithCollateral/KC/Tests/KCTrafficTests.cpp`; `reports/CITY-BLADE-01-validation.md`; `reports/evidence/CITY-BLADE-01-pie.png`
Done when: The city uses the exported kit and routes skyway traffic through `KCTrafficDirector`; its existing `EvaluateLoop`, `GetFlyingCount`, `FindVehicleNear`, and `MakePilotable` behavior remains valid; streaming cells load and unload without orphaned traffic; a fixed generation seed produces the same layout on repeat; `py -3 tools/ue.py test` and `py -3 tools/ue.py build` pass; the validation report records both results and the PIE capture shows the placed skyway and pad working in the city. Any numeric tuning is stored in `DA_Tuning`, not hard-coded in C++ or player-facing text.
Decisions: none
Depends on: CB01-ART-01

## Coverage

| Done-when clause or by-milestone row | Coverage |
|---|---|
| Procedural skyway and landing-pad kit is staged and exported for placement | CB01-ART-01 |
| External assets are avoided or commercial-release licences are recorded before import | CB01-ART-01 |
| City placement and skyway traffic use `KCTrafficDirector` and preserve its exposed behavior | CB01-TECH-01 |
| World Partition streaming remains safe | CB01-TECH-01 |
| Procedural generation is deterministic | CB01-TECH-01 |
| Numbers stay in `DA_Tuning` | CB01-TECH-01 |
| Test, build and PIE evidence are recorded | CB01-TECH-01 |
| M0 milestone Done-when clauses and by-milestone rows | DEFERRED (this standalone continuation is outside M0; M0 remains awaiting Isaac's go) |
