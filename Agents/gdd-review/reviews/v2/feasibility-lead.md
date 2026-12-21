# Feasibility Lead — Round 1 (v2)

## Core-loop mechanics (your lane)
- Board/brief (terms, fragments, payout): WORKS, DataTable + subsystem; terms (alive/dead/either) are a simple enum.
- Locate (witness, ledger, trail narrows zone): GAP, clue types named but no data model or what shrinks the zone; M1 needs one clue type.
- Identify (1.5 s scan, decoy alert, fragment match): GAP, depends on crowd-to-full-actor promotion with fragment clothing variants, which are listed as unsourced gaps.
- Chase (escape-point flee, search timer, tell): WORKS for one district via EQS/StateTree; "crowds part but slow hunter" and vault/drop NavMesh links are unspecified.
- Capture/kill (snare, tackle, stun, downed state): GAP, Fix A adds a downed state but nothing defines bind duration, evade odds or the downed-to-bound transition.
- Deliver and pay/debt (lockup, fee table, cap): WORKS, Fix C is fully numeric; interception by rivals/crew is MISSING for M1 scope.

## Findings
1. **Mark/decoy art and crowd promotion are the M1 critical path, and unsourced.** Mass crowd actors promoted to full actors on scan, with per-fragment clothing variants (coats, hats, glow patterns), is the core identify mechanic. The doc lists these variants under "Gaps to source or build" and gives no fallback. BLOCKING for M1. Fix: M1 uses a few hundred non-Mass actors with 6-8 fragment variants; defer Mass.
2. **Downed state is under-specified.** Fix A: "downed, not dead" for any lethal damage including falls, traffic, crew and rival fire, plus an "execute input". No downed duration, bleed-out, or who can revive or kill; a mark downed by a rival may be stolen. MAJOR. Fix: downed = stays down until bound or 60 s, then recovers; rivals ignore downed alive-only marks.
3. **Ledger clock and assigned contracts need systems the loop doesn't define.** Change 5 sets a 18-24 min real-time clock plus rival-hunter AI that races you to the mark, with mark state living off-screen. Needs a simulated rival completion roll. MAJOR for M1, fine later. Fix: defer to M2; M1 uses board-only contracts, with the rival as a timer roll (no AI).

Fixes A-C resolve their targets (story terms, barter limits, fee math). Fix A adds the downed state (finding 2). Fix C is clean, but "the debt can only grow past tranche via fees" is capped, which is fine.

**Summary:** The v2 fixes made payout, terms and fees buildable, but the identify step still rests on unsourced crowd-promotion and clothing-variant work, and the downed state is a new undefined mechanic. For M1, cut Mass crowd and the Ledger clock, and spec downed duration and the Locate clue.

## Round 2 — Cross-examination
- CONFLICT (Player Psychologist F2, Systems Designer F2: pause the Ledger clock, cap open contracts, let Ren decline): these patches add clock-pause states across chase/infiltration/menu and a decline flow. Cheaper and safer: defer the clock to M2 as I said. Patching a deferred feature is wasted M1 work.
- CONFLICT (Systems Designer F3, Adversarial QA F1: cap becomes running total, overflow costs Standing): Standing is a new system. For M1, keep the flat cap and log it as a tuning risk, not a MAJOR.
- CONNECTION (Adversarial QA F3 + Player Psychologist F1 + my F2): "downed" needs one spec serving AI, HUD and tests: a 60 s timer, rivals ignore it, bind completes delivery, HUD shows "DOWNED – bind to deliver". One enum state, small cost.
- CONNECTION (Business Analyst F2 + mine F1): one clue type (witness) is cheap only with actor-based crowds; Locate and Identify share the same variant art.
- REVISION: Locate downgraded from GAP to a trivial fixed-shrink rule once witness-only. Debt accounting (QA F2) upgraded for me: it is blocking, since the skyport gate needs a defined data model.
