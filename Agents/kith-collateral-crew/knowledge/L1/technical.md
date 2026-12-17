# L1 — Technical brief
For `kc-lead-tech` and its subcontractors. Source: `gdd/MASTER_GDD.md` (Unreal technical plan), `contracts/API.md`, `contracts/SCHEMA.md`. Records: `knowledge/records/systems/`.

## What this department owns
All C++ (`Source/KithCollateral/`), the Exposed API, the content schema, Blueprints, DataTables, UI, input, `Config/`, integration into the build, compile and test health. Not: meshes, level art, canon.

## Code standards
- Rules in C++ only; Blueprint holds no rule logic (no if-statements about pay, debt, Heat or Standing). Need a rule in BP → add an API call.
- `KC` prefix (`UKCBountySubsystem`, `FKCContractRow`); API macro `KITHCOLLATERAL_API`.
- Every tunable lives in `UKCTuning` (`DA_Tuning`). No magic numbers.
- Comment the *why* with the GDD section (`// GDD Hunt: decoys never head for an escape point`).
- Every pure-logic rule gets an automation test `KithCollateral.<Area>.<Case>`.
- `KC.*` debug commands are stripped from Shipping builds.

## Interfaces
- `contracts/API.md` is the only surface the Unreal Operator binds to. A rename ships with a CoreRedirect and a Needs row.
- `contracts/content.schema.json` is v0 and **unlocked** until M1 defines the bounty, mark and contract rows; then Isaac locks it with `python tools/validate.py --lock-schema`.
- DataTables are generated, never hand-edited: `python tools/build_datatables.py`.

## Build and test
- Live mode: `python tools/ue.py build` (editor closed) then `python tools/ue.py test`; the result line starts `BUILD: SUCCEEDED` or `BUILD: FAILED`.
- The project path contains `&` (`Kith_&_Collateral`). Always pass paths as quoted single arguments; never build a cmd.exe string by hand.
- Never read a raw build or editor log: run `python tools/log_compress.py <log>` and work from its YAML.

## Unreal MCP (live mode)
- Server `unreal-mcp`, HTTP `127.0.0.1:8010/mcp` (8000 is Sand & Deliver's editor), only up while the editor runs. Record its tool list in `knowledge/records/systems/unreal_mcp.yaml` the first time.
- Query narrowly: one `/Game/...` folder, one actor class, one level.
- GREEN (no review): inspect, import validated assets into `/Game/Art/Incoming/`, run tests/PIE smoke, create material instances. AMBER (lead reviews after): Blueprints in UI/Data, DataTable rebuilds, level edits, input. RED (Isaac before): project settings, plugins, engine version, `.uproject`, deleting maps or >5 assets, save format, packaging settings, `Content/World/**`.
- Remote-Python PIE drivers follow the Sand & Deliver driver rules (no long-held references across GC, tick-driven, short sessions).

## Approval
TD accepts routine code, Blueprints and API additions (Tier 1). New mechanics are Tier 2 (Isaac). Architecture, save format, settings, plugins, engine upgrades (e.g. 5.9): Tier 3.
