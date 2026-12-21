# v2 review summary: core loop with Fixes A–C (18 Dec 2026)

Six reviewers, Rounds 1 and 2, on `gdd-v2.txt`. Everything below traces to the files in this folder.

## What's actually in the core loop
| Step | Status | What's missing |
|---|---|---|
| Board / brief | WORKS | Contract terms aren't shown on the board card or the HUD tag (narrative, psychologist) |
| Locate | GAP (all 6) | No clue rules. M1 agreement: one witness clue that shrinks the zone by a fixed amount |
| Identify | WORKS on paper | Feasibility: rests on unsourced crowd promotion and clothing variants. M1: a few hundred plain actors with 6–8 variants, Mass later |
| Chase | GAP | Search-timer length, last-seen ghost, bind and hold times undefined |
| Capture / kill | GAP (all 6) | "Downed" has no rules: duration, flee, who can finish it, dead-only marks |
| Deliver | GAP | Intercept frequency undefined. Rival intercept is decorative for M1 except as a timer roll |
| Pay / debt | Fee table WORKS. Debt accounting MISSING, BLOCKING | What a tranche clears and when the skyport opens |

## Agreed fixes (candidates for v3)
1. **Debt:** tranches are principal only. Added debt (kit, fees) is a separate balance. The skyport opens when all tranches are paid and the amount owed is 0.
2. **One mark state machine:** Free → Downed → Bound → Delivered, branching on terms. Alive-only pays on Bound. Dead-only pays on an execute from Downed or Bound. Either shows both options, each with its pay. The HUD shows the state, and the mark's tag carries the terms icon.
3. **Terms visible** on the board card and the HUD tag.
4. **M1 Locate:** one witness clue with a fixed zone shrink.
5. **Clock:** one active assigned contract at a time. The clock pauses during an active chase or infiltration.

## Still disputed
- **Downed length:** 60 s and then the mark recovers, rivals ignore downed marks (feasibility, psychologist) vs about 20 s and then the mark flees, rivals can steal it (systems, QA, business).
- **Fees past the 20% cap:** cost Standing (QA, systems, psychologist) vs a running cap per tranche that shows a visible "waived" line (narrative, business) vs leave it flat and log it as a tuning risk (feasibility).
- **Ledger clock in M1:** defer to M2 (feasibility) vs keep it as a cheap timer roll, because it is the only hunt pressure (psychologist).

Process note: three reviewers appended Round 2 with a shell command instead of the Write tool (the content is intact). The narrative critic and player psychologist each skipped two colleague files.
