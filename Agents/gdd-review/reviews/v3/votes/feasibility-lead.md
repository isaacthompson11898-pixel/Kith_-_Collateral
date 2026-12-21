# Feasibility Lead — votes

## Disputes
- **D1 (downed): NC-D1.** One timer float, existing flee branch, rivals ignore downed marks so no M1 rival AI is needed.
- **D2 (fee overflow): NC-D2.** Running cap per tranche, waived overflow, one HUD line. No new Standing system to build in M1.
- **D3 (Ledger clock M1): QA-D3.** One timer plus one dice roll, pauses in chase, still gives hunt pressure with no rival AI.

## Lane fixes
- **PP-1:** AMEND: use one execute hold time (1.0 s, per QA-2) so the two proposals do not conflict.
- **PP-2:** APPROVE (and make SD-2 use the same 20 s search timer and 8 s ghost).
- **QA-1:** APPROVE. Separate Added Debt balance matches BA-2 and is buildable as two integers.
- **QA-2:** AMEND: Either-terms pay must match BA-1 (alive 100%, dead 50%); keep the 1.0 s hold.
- **NC-1:** APPROVE. Pure UI data from existing terms fields.
- **NC-2:** APPROVE. Event-driven lines with a cooldown are cheap.
- **SD-1:** AMEND: drop the 60 s no-clue search timer; keep one 20 s timer (PP-2/SD-2). Use 40%/15% shrink steps.
- **SD-2:** AMEND: deliver intercept must follow FL-2 (one roll, 30%, 0% at Heat 0). M1 has no rival AI, so a 50% rival fight is not buildable.
- **BA-1:** APPROVE. One pay formula, round once.
- **BA-2:** AMEND: first clue shrinks the zone 40% (not 50%) to match SD-1/PP-2, and keep the Ledger stub (QA-D3) in M1 rather than deferring it.
