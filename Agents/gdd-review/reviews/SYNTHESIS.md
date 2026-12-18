# Review Synthesis — Kith & Collateral GDD + proposed changes (18 Dec 2026)

Moderator synthesis of six reviews (systems-designer, narrative-critic, player-psychologist, feasibility-lead, adversarial-qa, business-analyst), Rounds 1 and 2. Everything below traces to the review files; the moderator adds no critiques of its own.

## 1. Top 5 issues (severity × confidence)

### 1. The assigned-contract clock (Proposal 5) has no time model and punishes the slow play the pillars reward — BLOCKING
- **Problem:** The 18–24 real-minute contacts, three-day nag ladder, rival hunter and 10% fee have no defined clock: nothing covers pausing, menus, save/load, stacking assignments, level or rank access, or what "finishing fast" earns. The clock runs against Pillar 3 ("Case it") and the Locate/identify steps.
- **Flagged by:** all six — systems-designer #1, player-psychologist #1, adversarial-qa #3, feasibility-lead #3, narrative-critic #3, business-analyst #3.
- **Cross-examination:** STRENGTHENED. Narrative-critic and business-analyst both raised it to BLOCKING in Round 2. Feasibility-lead kept it MAJOR but recommends cutting it from M1. The fee arithmetic was corrected (systems-designer, player-psychologist): the 10% fee is small on cheap contracts and harsh on organisation ones, so the real cost is the lost mark and the time pressure. Adversarial-qa added a save-scum exploit and an untestable "finish fast" rule.

### 2. Alive/dead terms (Proposal 1) collide with the pay rules, the story marks and every system that can kill a mark — BLOCKING (adversarial-qa) / MAJOR (others)
- **Problem:** "Dead pays 50%" and "payout quoted alive and dead" are still in the base text. Kill-only pay and bonuses are undefined. Alive-only marks can die from causes the player doesn't control (crew fire, rivals, traffic, the tier-3 grapple yank). The terms aren't shown before a mistake. "Lethal is first-class" no longer holds.
- **Flagged by:** systems-designer #4, adversarial-qa #2, player-psychologist #3, narrative-critic #1, feasibility-lead #4, business-analyst #3.
- **Cross-examination:** STRENGTHENED. Adversarial-qa and narrative-critic found the story chain can dead-end if a mark who holds a reveal (Kell, Pryce) dies. Feasibility-lead upgraded kill attribution to MAJOR, since a fair alive-only fail needs a cause-of-death record. Three reviewers converge on a "downed, not dead" state. Player-psychologist adds that kill-only marks need signposting and a first-hour teaching beat.

### 3. Debt is now mutable but the ₡60,000 / five-tranche structure is fixed, and penalties stack with no floor — BLOCKING (adversarial-qa) / MAJOR (others)
- **Problem:** Starting-kit debt, freed-mark debt, the 10% fee and the 25% escape fee have no amounts, no base, and no tranche that absorbs them. There is no debt cap, no rule for zero credits, and no recovery contract, so the game can become unwinnable without saying so.
- **Flagged by:** systems-designer #2, adversarial-qa #1 and #5, player-psychologist #2, feasibility-lead #4.
- **Cross-examination:** SURVIVED, with stronger evidence. Systems-designer withdrew its "double charge" claim but kept the core point. Adversarial-qa reframed the economy as bimodal: an overpaid ghost route and a failure treadmill, so set the floor first. Adversarial-qa also called the 10% timeout an exploit, since it is cheaper than the 25% escape fee. Business-analyst tied the spiral to refund risk. Feasibility-lead downgraded the arithmetic to MINOR from a feasibility view only.

### 4. Scope is several genre-sized games with no team size, dates or cut line — BLOCKING
- **Problem:** Crowd identification, chase, a full stealth sandbox, combat, a hover bike with chase AI, Heat, four progression tracks and the story all ship in 8–10 hours. Nothing is marked core, ship or cut, and the proposals add unowned systems on top.
- **Flagged by:** feasibility-lead #1, business-analyst #1 and #2 (systems-designer and business-analyst connect it to street bounties becoming filler).
- **Cross-examination:** SURVIVED intact on severity. Both owners keep it, and business-analyst proposes merging it into one ranked cut list with M1 pass/fail criteria. They disagree sharply on what to cut (see Disagreement B).

### 5. Pillar 1 depends on Mass-crowd-to-actor promotion with no prototype, fallback or performance budget — BLOCKING
- **Problem:** "Promoted to a full actor when scanned or bumped" carries the whole differentiator. Hitches, a stable identity for the mark across promotion, outfit variants on crowd LODs, and a performance target are all deferred.
- **Flagged by:** feasibility-lead #2. Picked up in Round 2 by player-psychologist and business-analyst.
- **Cross-examination:** STRENGTHENED. Player-psychologist: a promotion hitch becomes an unintended tell that replaces crowd-reading, so M1 needs a player-facing pass criterion ("a tester can't tell promoted from ambient actors"). Business-analyst: the only differentiator is also the riskiest and least market-tested, so M1 needs a business exit condition. Feasibility-lead noted no colleague had challenged it.

## 2. Unresolved disagreements (escalated to Isaac)

**A. What to do with the clock.**
- *Cut or replace it before M1* (business-analyst, feasibility-lead): replace Proposal 5 with a single highlighted "Ledger pin" (no clock, rival or fee), or keep one assignment open at a time, pause-safe, with the rival resolved as a timer and fee and no spawned agent. A nag clock spoils the M1 fun test.
- *Keep it, but give it a reason* (narrative-critic): tie urgency to Teodor's trail cooling, name the rival, and voice Dex as a reluctant enforcer. Player-psychologist accepts this only with a soft failure consequence (a lost lead or harder variant, not a fee).
- *Replace it with an economic pressure* (systems-designer): a capped, visible daily charge on the open tranche instead of the nag ladder, so speed saves money.
- **Decision escalated:** cut Proposal 5 from M1, rework it as a story-justified soft clock, or turn it into a carrying charge.

**B. What the spine of the game is, and so what gets cut.**
- *Business-analyst:* cut the exit branches, memory scenes, the four-track progression, hidden warrants and tier-3 gadgets. Cap street bounties to a tutorial set and make organisation contracts the spine.
- *Feasibility-lead:* those are cheap data cuts. The cost is per-level stealth content, crowd promotion and bike chase AI. Cut later organisation-contract levels, bike chase AI, body carry and pickpocketing, and keep street bounties as the main income.
- *Narrative-critic and player-psychologist:* the memory scenes are the only emotional spine and must stay core. Both agree the three-way exit can collapse to one ending with one Teodor beat.
- **Decision escalated:** street bounties or organisation contracts as the main income, and whether the memory scenes are core or cuttable.

**C. How serious the proposal spec holes are.**
- *Adversarial-qa:* BLOCKING, because the document says "the proposal wins" yet gives no replacement numbers, so no payout test can be written.
- *Feasibility-lead:* MAJOR, because a paragraph and a DataTable column fix each one; save BLOCKING for what editing can't fix (scope, crowd tech).
- **Decision escalated:** whether the proposals must be fully specified before M1 planning starts.

**D. The freedom barter (Proposal 4).**
- *Adversarial-qa:* min-maxers will farm it if items can be sold or a returning mark offers again.
- *Player-psychologist:* most players will learn to refuse it.
- *Business-analyst:* cut it; it needs a new item pipeline.
- *Narrative-critic:* make it a rare, written beat mirroring Teodor selling Ren.
- *Systems-designer:* keep it MINOR and contained.
- **Decision escalated:** keep it as an authored story beat, keep it as a system with tight rules, or cut it.

**E. Asset and engine risk.** Business-analyst lowered it to MINOR (a one-day licence check). Feasibility-lead raised it to MAJOR (freeze dependencies and the engine version at M0; the hover bike has no source). Escalated: is the M0 dependency freeze a gate?

## 3. Quick wins
1. **Protect story marks and alive-only marks.** Make the five story marks alive-only, exempt from the term roll and from rival kills. Give alive-only marks a "downed, not dead" state. (narrative-critic, adversarial-qa, feasibility-lead, systems-designer)
2. **Fence the barter.** One offer per mark, items drawn from a short authored list, items can't be sold, and delete or rewrite the old credit-bribe, "Money in" and Standing lines. (adversarial-qa, feasibility-lead, systems-designer)
3. **One failure-fee table and an honest debt display.** A single `FailureFee(quote, cause)` table covering escape, timeout and release, with a cap on total added debt. The HUD shows total owed and next tranche separately. (adversarial-qa, feasibility-lead, player-psychologist)

## 4. Verdict
The board does not consider this document ready to drive production. The base GDD already lacks a cut line and a crowd-tech fallback (feasibility-lead, business-analyst). The five proposals override base rules ("the proposal wins") without the numbers, terms or time model that would make them testable (adversarial-qa, systems-designer). The single change that matters most is to settle Proposal 5 before M1: give the assigned-contract clock a defined time model, stacking cap and failure cost, or cut it from M1. All six reviewers flagged it independently, it conflicts with two of the four pillars, and it would contaminate the M1 test of whether crowd identification is fun (feasibility-lead, player-psychologist).
