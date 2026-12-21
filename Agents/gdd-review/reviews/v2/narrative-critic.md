# Narrative Critic — Round 1 (v2)

## Core-loop mechanics (your lane)
- Contract framing (alive/dead/either, opening "kill or capture" line): WORKS. Terms are per-bounty and testable.
- Board brief (name, offence, district, 2-3 fragments, quoted pay alive/dead): GAP. Brief does not show the terms (alive-only/dead-only/either) or a deadline.
- Handler escalation Day 1-3 + rival: WORKS for text and timing; GAP on what each line triggers mechanically (the fee is mentioned only in Day 3).
- Story marks as gameplay (Fix A, alive-only, downed not dead): WORKS.
- Dead-only marks: MISSING. Fix A covers alive-only; there is no rule for a dead-only mark who is bound or downed alive, and no execute-equivalent.
- Barter (Fix B): GAP. The offer moment, the player's accept/refuse prompt and the item's disclosure before choosing are not specified.

## Findings
1. **Terms never reach the board** · "Brief" phase still lists only name/offence/district/fragments; proposal 1 adds terms but nothing says they are displayed in the brief or on the HUD · MAJOR · Add the terms and failure consequence to the board card and to the handler's contract message.
2. **Dead-only marks undefined** · Proposal 1 says "some marks must be killed" but Fix A only handles alive-only; dead-only capture pays what? Can Ren bind and then execute? · MAJOR · State that a bound dead-only mark can be finished by an execute input, and a delivered-alive one pays nothing, mirroring Fix A.
3. **Handler escalation is flat text, not state** · Proposal 5 gives Day 1-3 lines, but there is no rule for multiple open assigned contracts, an assigned contract on a mark Ren has already escaped, or a rival that spawns inside a chase · MINOR · Limit to one active assigned contract and pause the clock while a hunt is in progress.

Fixes A-C: A resolves story-mark and alive-only conflicts but creates the dead-only gap (finding 2). B resolves the barter-pay confusion. C resolves the fee table, but the 20% cap waives fees silently, so a late-game timeout can cost nothing, which weakens the handler's Day 3 threat line.

**Summary:** The contract framing and story-mark rules are buildable, but the terms are not surfaced to the player at the brief and dead-only marks have no rules. The handler pressure works as text and needs one-active-contract and clock-pause rules.

## Round 2 — Cross-examination
- **CONFLICT (Adversarial QA #1):** QA wants over-cap fees to cost Standing. I disagree: a new currency adds a system the core loop does not have, and the handler's Day 3 threat needs only a visible cost. I back Systems Designer #3: a running cap per tranche that resets when the tranche is paid. Fees stay visible in the HUD, and over-cap failures show a "waived" line so the handler's threat reads as real.
- **CONNECTION (Player Psychologist #1 + my #2 + QA #3):** the proposed "DOWNED – bind to deliver" prompt is wrong for a dead-only mark. It would tell the player to deliver someone who pays nothing. The downed state machine must branch on terms: alive-only shows "bind", dead-only shows "execute", and either-terms show both with pay quoted. The tag icon must carry the terms, which also fixes my #1.
- **REVISION:** I upgrade finding 3 (clock pause and one active contract) to MAJOR. Systems, Psychologist and I all found it independently, and it is the clearest source of a mid-hunt clock firing. I withdraw my objection that the 20% cap is only a narrative problem. QA and Systems show it is an accounting hole that tests cannot close.
