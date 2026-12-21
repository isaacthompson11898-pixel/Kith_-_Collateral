# Adversarial QA — Round 1 (v2)

## Core-loop mechanics (your lane)
- Board/brief (terms alive/dead/either, 2-3 fragments, quoted pay): WORKS
- Locate (search zone narrowed by clues): GAP. No clue count, no fail state if the zone never narrows.
- Identify (1.5 s scan, decoy alert, tell on bolt): WORKS
- Chase/capture/deliver (escape point, search timer, bind, intercept): GAP. "Downed" alive-only state is new and undefined; kill-only marks have no non-lethal rule.
- Failure fees (Fix C table + 20% cap): GAP. Cap window and reset are undefined.
- Debt/pay (tranches, starting-kit debt, fees): MISSING. What a tranche payment actually clears is not defined.

## Findings
1. **The cap makes failure free.** Added debt is capped at 20% of the current tranche, with the excess "waived". Tranche 1 is ₡6,000, so the cap is ₡1,200. After that, escape, timeout, release and execute all cost nothing. A player can then farm barter items, or ignore assigned contracts, at zero cost. The cap has no window or reset (per tranche? per day?). MAJOR. Fix: define the cap window and reset, and make fees beyond the cap cost Standing instead of vanishing.
2. **Debt accounting does not close.** Starting-kit cost and every fee are added to the debt, but the debt is fixed at ₡60,000 in five tranches whose amounts sum to 60k. The GDD never says what a tranche payment clears, or whether the extra debt gates the final tranche or a level unlock. The HUD splits "total debt" from "next tranche", so the player can pay a tranche and still owe money. BLOCKING. Fix: state that tranche N is principal only and unlocks level N+1. Extra debt is a separate balance that must be zero before the skyport opens, and it can be paid at any time.
3. **"Downed" is undefined.** Fix A turns any lethal damage into a downed state, but the GDD does not say whether a downed mark can flee, bleed out or despawn, or whether rivals and Enforcers can finish them. It also does not say what a kill-only mark does when stunned, or what happens if a bargaining alive-only mark goes down. This makes alive-only marks effectively invulnerable, which is an exploit, and tests cannot be written without it. MAJOR. Fix: give downed a state machine (a timer, a recovery or flee rule, who can execute) and one line for kill-only marks.

## Round 2 — Cross-examination
**CONFLICT (Systems F3 vs mine F1):** A per-tranche running cap that resets on payment still makes failure free after the first ~₡1,200 of fees. Resetting it does not fix that. Fees past the cap must cost something else (Standing, a re-spawn, lost time).

**CONFLICT (Feasibility F2):** "Downed recovers after 60 s" lets a mark stand up and flee mid-delivery. That needs a bind window, or alive-only marks are unkillable and escape-proof.

**CONNECTION (Narrative F2 + Psychologist F1 + mine F3):** A dead-only mark who is downed alive and then bound has no resolution. The execute input is also undefined, and the HUD never shows it. This is one state-machine hole, three lenses.

**REVISION:** Systems' "separate balance, skyport needs tranches paid and owed = 0" matches my F2 fix, so I am keeping BLOCKING and adopting their wording. I downgrade my "Locate" GAP to MINOR for M1, per Business Analyst's one-clue scope cut.
