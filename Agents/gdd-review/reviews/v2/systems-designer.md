# Systems Designer — Round 1 (v2)

## Core-loop mechanics (your lane)
- Board/brief (fragments, terms, quoted pay): WORKS
- Locate (search zone narrowed by clues): GAP — no rule for how much each clue shrinks the zone, or what happens if you skip clues.
- Identify (1.5 s hold, decoy raises alert, tell on bolt): WORKS
- Chase/capture (escape points, search timer, Evaded, downed rule): GAP — search timer duration, capture durations and bind/hold-time values undefined.
- Deliver (lockup/drone, intercepts): GAP — intercept frequency and loss consequence undefined.
- Pay/debt (tranche table, one fee table, cap, HUD): WORKS, but tranche payment trigger and the starting-kit debt amount are MISSING.

## Findings
1. Debt can never clear predictably · Fix B/C add fees to debt, Change 3 adds kit cost, yet the five tranches total ₡60,000 exactly and no "clears debt" rule says whether added debt raises the final tranche or is a separate sixth payment · BLOCKING · State that added debt is a separate balance; the skyport opens at tranches paid AND total owed = 0, and the tranches get a defined pay order.
2. Assigned-contract clock vs. alive-only/terms · Change 5 forces a bounty every 18–24 minutes, a 10% fee and a rival at 3–4 days (about 54–96 real minutes), but a normal hunt takes 8–15 min plus Locate. Nothing says how many assigned contracts can be open, whether the clock pauses in menus/stealth infiltrations, or what happens if the assigned mark is an organisation contract (ghost scouting alone can exceed the window) · MAJOR · Cap open assigned contracts at 1, pause the clock during infiltrations, and exclude organisation contracts from assignment.
3. Cap makes failure costless late · Fix C caps added debt at 20% of the current tranche and waives the rest. Tranche 1 cap is ₡1,200, so an escape fee on a ₡2,000–3,500 organisation contract (25% is up to ₡875) fits, but repeated failures in the same tranche hit the cap quickly, then are free. Does the cap reset per tranche or accumulate? Unstated · MAJOR · Make the cap a running total per tranche, reset when the tranche is paid.

Fix A resolves the alive-only kill ambiguity and creates a new edge: gunfire "downed" state needs a rule for rival-hunter capture of a downed mark. Fix B closes the credits/barter conflict. Fix C resolves the fee-source conflict but creates finding 3.

## Round 2 — Cross-examination
- CONFLICT (Feasibility F2: "rivals ignore downed marks; recover after 60 s"): I disagree with a flat recovery. Auto-recovery makes downed an unbounded stall and re-opens the chase loop. Downed should be a timed state (about 20 s) that ends in a defined outcome (the mark flees at a reduced speed, or is bound), with rivals able to steal it. Rival theft is the only live pressure on a downed alive-only mark, so ignoring it makes the mark safe, which is QA F3's exploit.
- CONNECTION (Psychologist F1 + QA F3 + Narrative F2): the downed state, the execute input and dead-only terms are one state machine (Free, Downed, Bound, Delivered). Alive-only pays on Bound, dead-only pays on execute from Bound or Downed, and the HUD shows the state. Specify it once.
- CONNECTION (QA F1 + Business F3): the 20% cap is the real hole. I now agree with QA that overflow should cost Standing, not nothing.
- REVISION: I downgrade my cap finding to MINOR once cap overflow converts to Standing, and I withdraw my "exclude organisation contracts" fix, because Narrative's one-active-contract rule covers it.
