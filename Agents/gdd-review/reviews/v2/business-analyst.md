# Business Analyst — Round 1 (v2)

## Core-loop mechanics (your lane)
- Board/brief (name, offence, fragments, terms alive/dead/either): WORKS, load-bearing for M1.
- Locate (search zone, witnesses, ledgers, trails): GAP, four clue types listed, none defined; M1 needs one.
- Identify (1.5 s scan, decoy alert, bolt tell): WORKS, the differentiator; build first.
- Chase/capture (escape points, search timer, snare/tackle, downed state): WORKS, but alive-only "downed" state is new and untested.
- Deliver + pay (lockup, pay rules, interventions): GAP, pay modifiers stack but order and rounding are undefined; rival intercept is decorative for M1.
- Debt/fees (Fix C table, cap): WORKS on paper. Ledger clock, barter, Heat, organisation contracts, hidden warrants: decorative for M1, defer.

## Findings
1. Pay and terms are tangled across three sections. Original "dead 50%", "no-Heat +15%", "ghost +30%", "bribe pays" (Pay rules) versus proposals 1 and 4 and Fixes A–C. Fix B removes the bribe rule, but "dead pays 50%" conflicts with dead-only and alive-only marks (kill pays nothing or full). MAJOR. Fix: one pay table by terms (alive-only / dead-only / either) with modifier order.
2. Locate has no minimum definition. Brief and Locate phases name four clue types and no rules, yet M1 is "board to lockup". MAJOR. Fix: M1 ships one clue type (witness) that shrinks the zone by a fixed amount.
3. Fix C's cap is unclear as a loop pressure: failure fees are added to debt but capped at 20% of the current tranche. Escape fee 25% of ₡150–600 is trivial, so failure is nearly free and the hard-tier re-spawn is the only real cost. Also the first tranche (₡6,000) plus the starting-kit debt (proposal 3) has no stated amount. MINOR. Fix: state the starting-kit cost and confirm an escape costs more than time.

Fixes A–C resolve the alive-only death hole and fee inconsistency. They create the pay-table conflict (finding 1) and an undefined "downed" state for the AI and capture code.

## Summary
The identify, chase and capture loop is buildable for M1, but Locate and pay terms need minimum definitions first. Defer the Ledger clock, barter, organisation contracts, hidden warrants and Heat past M1.

## Round 2 — Cross-examination
- CONFLICT (vs Systems Designer/QA, cap): "Cap resets per tranche" is not enough. QA's Standing-for-overflow fix invents a new currency; for M1 I'd rather make the cap per-tranche running total and treat the remainder as a plain time cost. Standing is a Heat-like system I already deferred.
- CONFLICT (vs Feasibility, "rivals ignore downed marks"): wrong for the loop. Rival theft of a downed mark is the only intercept pressure in Deliver. Keep it, but only as a timer roll (Feasibility's own rival-roll idea).
- CONNECTION (Feasibility + Psychologist): downed needs one spec serving both: 60 s timer, HUD "DOWNED – bind to deliver". The same state answers QA's kill-only question (kill-only: downed = paid).
- CONNECTION (Systems + QA): debt-as-separate-balance fixes my pay-table finding too: tranche = principal only, so modifiers touch only the credit payout.
- REVISION: Finding 3 upgraded MINOR to MAJOR; the cap makes failure free, as QA shows. Locate stays MAJOR.
