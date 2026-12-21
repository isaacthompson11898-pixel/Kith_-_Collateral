# Adversarial QA — fix proposals

## Disputes
- **QA-D1 Downed state:** Downed lasts 25 s. Rivals and Enforcers cannot finish a downed mark; only Ren's execute can. A downed mark cannot move or flee while the timer runs. At 0 s they stand up at 30% HP, flee again and the contract chase timer resumes. Binding takes 3 s of hold in range and freezes the timer. A rival may bind (steal) a downed mark, but only on contracts where rivals are already active (never story marks). Rationale: it is long enough to reach the mark, short enough that "alive-only" is not invulnerable, and the bind step makes the outcome testable.
- **QA-D2 Fees past the 20% cap:** Overflow converts to Standing loss: -1 Standing point per ₡100 waived, floored at -10 per event, applied to the organisation that posted the contract. The cap is per tranche and resets when that tranche is paid. The HUD logs a "Waived ₡X, Standing -Y" line. Rationale: failure never becomes free, and it needs no new currency.
- **QA-D3 Ledger clock in M1:** In, as a single timer roll. One assigned contract at a time, no escalation text. At 3 in-game days a rival hunter rolls at 50% to complete the contract and charge the 10% fee. Pauses during chase or infiltration. Rationale: it is the only hunt pressure, and it costs one timer plus one dice roll.

## Lane fixes
- **QA-1 Debt accounting and skyport gate.** Tranches 1–5 are principal only (₡6k/9k/12k/15k/18k). Starting-kit cost and fees go into a separate Added Debt balance. Paying tranche N unlocks level N+1. The skyport opens only when all 5 tranches are paid and Added Debt = 0. Added Debt can be paid down at any time, and credits never go below ₡0. Closes: the "paid a tranche but still owe" dead end, and gives debt tests a pass/fail criterion.
- **QA-2 Execute input and dead-only marks.** Execute is a held input (1.0 s, cancellable) that works only on a Downed or Bound mark within 2 m. Alive-only: execute ends the contract with no pay and a 25% fee. Dead-only: a downed or bound mark pays 100% on execute and 0% if delivered, and the HUD shows "Execute required". Either: shows both options with their pay (alive 100%, dead 50%). Closes: the dead-only mark that is bound and has no resolution, accidental executes, and invulnerable alive-only marks.

done
