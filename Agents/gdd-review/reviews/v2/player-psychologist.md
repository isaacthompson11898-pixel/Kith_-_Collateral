# Player Psychologist — Round 1 (v2)

## Core-loop mechanics (your lane)
- Board/brief (name, offence, 2-3 fragments, terms alive/dead/either): WORKS, but terms display and fragment readability are unspecified (see F1).
- Locate (search zone, clue types): GAP. Clues are listed, but there is no feedback on how much each narrows the zone.
- Identify (1.5 s hold, decoy cost, bolt tell, shape-based fragments): WORKS. Fairness rules are concrete.
- Chase (tag, search timer on lost LOS, "Evaded" flash): GAP. The search timer length and the last-seen ghost's visibility are undefined.
- Capture/kill (bind, tackle, downed state, execute input): GAP. Downed is invisible unless the HUD says so, and the execute input is undefined.
- Deliver, pay and debt (fees added to debt, 20% cap, HUD split): WORKS. The assigned-contract clock and its escalation lines are defined, but the clock's pause behaviour (mid-chase, mid-infiltration) is MISSING.

## Findings
1. **Alive-only downed state is unreadable.** Fix A makes lethal damage "downed, not dead", but nothing tells the player the mark is downed, that alive-only terms forgive the accident, or that a finishing input exists. A player who sees a body after a fall will assume failure and reload, or will hit execute by habit. · Fix A; Fairness rules (no downed cue) · MAJOR · Add a HUD state "DOWNED – bind to deliver" with a mark-icon change, and show the terms icon on the tag during the chase.
2. **The Ledger clock punishes the exact play the game promotes.** Contacts arrive every 18-24 real minutes, and a bounty takes 8-15 minutes. An infiltration of an organisation contract can overrun the clock, and the escalation lines read as nagging with no way to defer. Fix C's timeout fee is capped, but the stress is not. · Proposed change 5; Fix C · MAJOR · Pause the clock during an active chase or infiltration, and let Ren decline one assigned contract per tranche.
3. **Debt feels like a treadmill.** Starting kit adds to the debt (change 3), fees add to it (Fix C), and gear is bought from the same credits. Fix C's separate HUD lines show it honestly, but a new player's first hour can end with the debt higher than ₡60,000 and no clear sense of progress. · Change 3; Fix C · MINOR · State the starting-kit cost in the opening scene and show a "tranche progress" bar that only goes up.

**Fixes A–C:** A and C resolve the old ambiguity (kills, credits below zero). They create the finding 1 visibility gap and, with the cap, a flat penalty that reduces late-tranche consequence.

Summary: The core loop is mostly buildable, and the Identify step is the best-specified part. The biggest player risks are an unreadable downed state and an assigned-contract clock that can fire mid-hunt.

## Round 2 — Cross-examination
- CONFLICT (Feasibility F3, defer clock to M2): I disagree. The clock is the only pressure that makes Locate/Identify feel like a hunt rather than a chore; cut it and M1 playtests will not reveal whether the loop sustains tension. Keep it, but as Feasibility's cheap timer roll, with my pause-in-chase fix.
- CONFLICT (Systems F3 / QA F1, cap makes failure free): I partly disagree. Waived debt is not free if the player sees the miss. Show the waived amount on the HUD as "forgiven" and add a Standing hit (QA's fix), or the lesson is lost.
- CONNECTION (QA F3 + my F1 + Feasibility F2): downed is a state-machine gap, a readability gap and a rival-theft gap together. One spec: 60 s timer shown as a countdown ring on the mark, rivals ignore it, bind input prompts on proximity.
- REVISION: I downgrade my debt-treadmill F3 to withdrawn; Systems/QA F1 (separate balance, principal-only tranches) fixes it and is the real BLOCKING item. I upgrade Locate from GAP to MAJOR: all four of us flagged it.
