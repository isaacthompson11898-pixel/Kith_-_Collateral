# Content schema — v0 (UNLOCKED)
Owner: **kc-lead-tech**. Machine version: `contracts/content.schema.json`.

No content file types yet. M1 adds the first ones (bounties, marks, description fragments); then Isaac locks the schema with `python tools/validate.py --lock-schema`.

## Conventions (carried over from Sand & Deliver)
- Files live in `<project_root>/Docs/Content/`. A file follows the schema of the key whose stem it starts with (`bounties_m1.json` → `bounties.json`).
- Each file is one JSON object with a single array under `array_key`; every row has a unique `id_field`, which becomes the DataTable row name.
- Field names are snake_case and identical in JSON, the `DT_*.csv` headers and the C++ row struct (`Source/KithCollateral/KC/KCContentRows.h`).
- No numbers in content: pay, debt, Heat and costs come from `DA_Tuning`.

**hub_ids** (city levels): `foundation`, `undertrack`, `freightline_docks`, `halo_row`, `glasswater_exchange`, `skyport`.
**npc_ids:** `player` only, until M1 adds the cast.
