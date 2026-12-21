# v3 fix vote results and core-loop review (18 Dec 2026)

Six reviewers each proposed fixes (`proposals/`), then voted on everyone else's (`votes/`). Reviewers could not vote for their own option on a dispute.

## Disputes
| Dispute | Votes | Result |
|---|---|---|
| D1 Downed | NC-D1 ×3 (QA, FL, PP) · FL-D1 ×2 (BA, SD) · QA-D1 ×1 (NC) | **NC-D1 wins.** 30 s timer shown on the tag. Only Ren can bind, execute or deliver a downed mark, and rivals ignore downed marks. At 0 s the mark stands at 25% health and flees, and the chase resumes. FL-D1 is the same apart from the rival rule, so 5 of 6 back 30 s then stand and flee. |
| D2 Fees past the cap | Waived with a visible line: NC-D2 ×2, FL-D2 ×1 · Standing loss: QA-D2 ×2, SD-D2 ×1 | **Tied 3–3, escalated.** Both sides agree: a running cap per tranche that resets on payment, with a visible "waived ₡X" line. The split is whether overflow also costs Standing (−1 per ₡100, at most −10 per event). QA's vote notes the fallback: if Standing isn't built in M1, use NC-D2. |
| D3 Ledger clock in M1 | FL-D3 ×3 (QA, BA, SD) · QA-D3, PP-D3, SD-D3 ×1 each | **FL-D3 wins.** All six want some clock in M1; nobody voted for "out". Accepting a contract sets a 20-minute deadline. On expiry a seeded 40% roll marks it "taken by rival" and charges the 10% fee. The timer pauses during a chase. No rival AI and no off-screen state. |

## Lane fixes
| Fix | Votes (approve / amend / reject) | Status and agreed amendment |
|---|---|---|
| QA-1 Debt accounting | 5/0/0 | **Unanimous.** Tranches are principal only. Kit cost and fees go into a separate Added Debt balance. Tranche N opens level N+1. The skyport needs all tranches paid and Added Debt = 0. Credits never go below ₡0. |
| BA-1 One pay table | 5/0/0 | **Unanimous.** Pay = quoted × terms factor × (1 + additive bonuses), rounded down once. Alive-only bound 100%. Dead-only executed 100%. Either: alive 100% or dead 50%. Alive-only executed: ₡0 plus the 25% fee. Dead-only delivered alive: ₡0. |
| NC-2 Handler lines on state | 5/0/0 | **Unanimous.** Dex speaks on Downed, Bound and Escape (naming the fee). Each line plays at most once per contract, with a 20 s cooldown. |
| NC-1 Terms on board card and tag | 4/1/0 | **Passed.** Terms icon and text, both payouts and the fee shown on the card, handler message and tag. Pay figures defer to BA-1. |
| PP-1 Tag readability | 4/1/0 | **Passed.** Terms icon plus a state word (FREE / DOWNED / BOUND), shown by shape as well as colour, plus bind and execute prompts. |
| PP-2 Locate feedback and search timer | 4/1/0 | **Passed.** A visible pulse when the zone shrinks. Last-seen ghost 8 s. Search timer 20 s, shown as a draining ring. |
| FL-1 M1 crowd fallback | 4/1/0 | **Passed.** Plain `ACharacter` crowd, not Mass, with 8 clothing variants. Each bounty has 1 mark and 6 decoys (3 match one fragment, 3 match two). Scan: 1.5 s hold, 20 m, a decoy scan adds +15 alert. Cull to 60 live actors. The BA amendment: size the crowd to what the M1 street needs, not a fixed 200. |
| QA-2 Execute input | 3/2/0 | **Passed.** Execute only on a Downed or Bound mark within 2 m. Either-terms pay per BA-1. **Hold time still open:** 1.0 s (QA, FL) or 1.5 s with a confirm (PP). |
| SD-2 Chase, bind, deliver timings | 3/2/0 | **Passed, amended.** Bind hold: 2 s with the snare, 3 s by hand. Search 20 s, ghost 8 s (per PP-2). Deliver intercept uses FL-2's single roll, not 50% on levels 3–5. |
| SD-1 Locate | 0/5/0 | **Passed, amended.** Two witness clues shrink the zone to 40%, then 15%. The 60 s no-clue search timer is dropped; it stays 20 s. |
| FL-2 Locate model and deliver intercept | 2/3/0 | **Passed, amended.** Use SD-1's zone steps instead of the ×0.6 multiplier. Deliver: one roll at the halfway point, 30% chance of 2 crew, 0% at Heat 0. |
| BA-2 M1 scope line | 0/5/0 | **Passed, amended.** The M1 loop is Brief → witness clues → Identify → Chase → Downed or Bound → Deliver → pay → fees. The ₡1,500 kit debt goes into Added Debt. The FL-D3 clock stays in M1. Barter, Heat, organisation contracts and hidden warrants are deferred. |

## The M1 core loop with the agreed fixes
1. **Board.** The card shows the terms icon, alive and dead pay, and the fee in credits. Accepting starts a 20-minute deadline.
2. **Locate.** The search zone starts at 150 m. Each of two witnesses (about 5–20 s each) shrinks it to 40%, then 15%, with a visible pulse.
3. **Identify.** Plain-actor crowd with 1 mark and 6 decoys. 1.5 s scan, 20 m range, +15 alert on a wrong scan.
4. **Chase.** The mark runs for an escape point. Lose sight and an 8 s ghost appears, then a 20 s search ring, then the mark is lost. The deadline pauses during the chase.
5. **Capture.** Lethal damage downs the mark for 30 s. Only Ren can act on them: bind (2–3 s) or execute (1.0–1.5 s hold). If the timer runs out they flee at 25% health. The tag shows terms and state, and Dex comments.
6. **Deliver.** One intercept roll at the halfway point.
7. **Pay.** BA-1 formula. Failures go into Added Debt at 25% (escape, execute, release) or 10% (timeout), capped at 20% of the tranche.
8. **Debt.** Tranches are principal only. The skyport needs Added Debt = 0.

**Gaps the votes left open**
- **The deliver intercept won't fire in M1.** It is 0% at Heat 0, and Heat is deferred from M1 (QA's vote). Either drop the Heat condition for M1 or accept that intercepts go untested.
- **The clock now differs from your design.** FL-D3 puts a deadline on contracts you accept, instead of the Ledger sending an assigned bounty every 18–24 minutes, and the Day 1–3 escalation lines aren't in M1. NC-2 still expects Day lines, so those two need lining up.
- **Two decisions are yours:** D2 (should overflow also cost Standing?) and the execute hold time (1.0 s, or 1.5 s with a confirm).
