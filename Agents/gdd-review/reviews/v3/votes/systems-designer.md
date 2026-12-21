# Systems Designer — votes

## Disputes
- **D1 (downed): FL-D1.** One float, stand at 25% and flee via the existing chase branch; 30 s is long enough to decide bind vs execute and needs no new AI.
- **D2 (fee overflow): QA-D2.** Converting overflow to Standing loss keeps failure costly after the cap, so the escape/fee loop still bites. It is the closest to my SD-D2 and uses a defined rate (1 per ₡100, floor -10).
- **D3 (Ledger clock in M1): FL-D3.** A deadline plus one seeded roll and the 10% fee is the cheapest working hunt pressure, with no rival AI or off-screen state.

## Lane fixes
- **PP-1:** APPROVE.
- **PP-2:** APPROVE (20 s search, 8 s ghost; SD-2's 5 s ghost yields to this). The 40% shrink must read as SD-1's 40%/15% ladder.
- **QA-1:** APPROVE.
- **QA-2:** APPROVE.
- **NC-1:** APPROVE.
- **NC-2:** APPROVE.
- **BA-1:** APPROVE.
- **BA-2:** AMEND: witness clue shrinks the zone to 40% then 15% (SD-1), not 50%. The ₡1,500 kit debt goes in Added Debt per QA-1, not "added to the tranche".
- **FL-1:** APPROVE.
- **FL-2:** AMEND: use SD-1 zone values (100% -> 40% -> 15%) in place of the 0.6 multiplier. The 54 m floor then becomes 15% of the 150 m zone. Keep the deliver intercept at 0% on Heat 0 and fold it into SD-2's single intercept per delivery.
