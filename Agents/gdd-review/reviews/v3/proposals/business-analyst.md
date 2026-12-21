# Business Analyst — fix proposals

## Disputes

- **BA-D1 Downed state:** 25 s timer. Ending: the mark stands and flees with 50% HP toward the nearest escape point, and the search timer restarts. A downed mark can be bound at any time to stop the timer. Rivals may take a downed mark only by a timer roll: 25% per 10 s of downing, once per mark, not on story marks (Fix A). Rationale: it is the only Deliver pressure, and a roll costs almost no AI work.
- **BA-D2 Fees past the 20% cap:** a running cap per tranche. Overflow is waived, and the debt screen shows a line "Waived: ₡X" so the player sees it. Overflow adds a hard-tier bump: the mark returns one tier up (already true for an escape). Rationale: no new currency (Standing), and failure still has a cost beyond credits.
- **BA-D3 Ledger clock in M1:** out. Add a stub: one assigned contract at game start, no timer, no escalation lines, no 10% fee. The full clock ships in M2. Rationale: M1 proves one hunt, and the clock needs pause rules, escalation text and a rival AI that M1 does not have.

## Lane fixes

- **BA-1 One pay table by terms.**
  - Rule: pay = quoted × terms factor × (1 + sum of bonuses), rounded down to a whole ₡ once, at the end. Bonuses are additive: no-Heat capture +15%, ghosted organisation contract +30%.
  - Terms factor: alive-only paid on Bound = 100%; dead-only paid on execute = 100%; either = 100% alive or 50% dead. Alive-only executed = ₡0 plus the 25% fee. Dead-only captured and bound = ₡0 (not delivered).
  - Closes: the "dead pays 50%" conflict with terms, and the undefined modifier order.
- **BA-2 M1 scope line for the loop.**
  - Rule: M1 = Brief → one witness clue (shrinks the zone by 50%) → Identify → Chase → Downed or Bound → Deliver → pay (BA-1) → escape fee (BA-D2). The starting-kit debt is ₡1,500, added to the ₡6,000 tranche as a separate balance. Deferred: clock, barter, Heat, organisation contracts, hidden warrants.
  - Closes: Locate GAP, the unstated starting-kit cost, and the "escape is nearly free" finding.

done
