# Business Analyst — votes

## Disputes
- D1 (downed): FL-D1. 30 s is long enough to bind, reuses the existing flee branch, needs no new AI or rival rules in M1.
- D2 (fee overflow): FL-D2. Waive the overflow and show a "waived" line. This costs one integer and one HUD row, and adds no Standing system in M1.
- D3 (Ledger clock in M1): FL-D3. A 20 min deadline, one seeded roll and the 10% fee gives hunt pressure with no rival AI, at about 40 lines.

## Lane fixes
- PP-1: APPROVE
- PP-2: APPROVE
- QA-1: APPROVE (also settles the debt and skyport accounting)
- QA-2: APPROVE
- NC-1: APPROVE
- NC-2: APPROVE
- SD-1: AMEND: drop the 60 s no-clue search timer, since PP-2 and SD-2 fix it at 20 s. Use one set of zone-shrink numbers shared with FL-2 (0.6x per clue), not 40%/15%.
- SD-2: APPROVE (but use FL-2's single 30% intercept roll, with no level split)
- FL-1: AMEND: keep the 60-live-actor cull and the plain `ACharacter` crowd. Cut the 200 total to what the M1 street needs, and keep the scan trace hold as written.
- FL-2: APPROVE
