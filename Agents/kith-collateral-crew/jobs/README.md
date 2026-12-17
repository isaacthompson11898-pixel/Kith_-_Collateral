# Jobs: contracts between leads and subcontractors
- `open/<id>.yaml`: a lead's contract (`python tools/jobs.py new <lead> <specialist>`, then `check`).
- `results/<id>.result.yaml`: the specialist's answer (`check-result`).
- `done/<M>/`: closed pairs (`close <id> <verdict>`), with usage logged to `telemetry/usage.jsonl`.
- `toolbelts.yaml`: who may call whom, with which tools and budgets (Isaac-owned).
- `schema/`: JSON Schema reference for both files.
Path rule: `crew/...` = this crew folder; anything else = the project root from `config.md`.
