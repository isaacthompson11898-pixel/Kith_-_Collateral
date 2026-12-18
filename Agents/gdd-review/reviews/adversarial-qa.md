# Adversarial QA — Round 1

## 1. Starting-kit debt breaks the tranche math and the "₡60,000" win condition (BLOCKING)

**Problem.** The debt is fixed at ₡60,000 in five tranches (6k+9k+12k+15k+18k = 60k exactly). Proposal 3 adds the cost of the starting gear to the debt, and Proposals 4 and 5 add more (barter-failures "add to the debt", 10% failure fees). Nothing says which tranche absorbs the extra. Questions the doc cannot answer:
- Is a tranche a fixed amount, or a share of the current total?
- Does the fifth tranche still "clear the contract" once the total is above 60k?
- If the kit cost lands on tranche 1, is tranche 1 now above ₡6,000? If it is a sixth lump, the "five tranches" decision and the level-gating table no longer hold.
- Does the Ledger's gear-terminal discount ("Ledger Standing: cheaper gear") apply to debt-financed starting kit?

The Overview, the Decisions table ("₡60,000 in five tranches") and the economy table all state the fixed number. The proposal says "where they conflict, the proposal wins", but it gives no replacement numbers.

**Source.** Economy table and "The debt is ₡60,000, paid in five tranches"; Decisions: "Debt"; Proposal 3 gives no figure for the kit cost; Proposal 4 "adds to the debt"; Proposal 5 "10% fee".

## 2. Alive-only / dead-only terms collide with the pay rules, bargaining, delivery, and every system that can kill a mark (BLOCKING)

**Problem.**
- The existing pay rules say "a dead mark pays 50%" and the Hunt section quotes "alive and dead" payouts for every bounty. Proposal 1 makes killing an alive-only mark pay nothing and makes some marks kill-only. For kill-only marks the doc never says whether they pay 100% or 50% of the quote. It also never says what a capture of a kill-only mark does (fail? pay?). Existing bonuses (+15% clean capture, +30% ghosted org contract) are undefined on kill-only terms.
- Alive-only marks can die from causes the player does not control. Examples: crew gunfire or rival hunters during Deliver ("Rival hunters and the mark's crew can intercept"), a rival hunter's kill (Proposal 5), Heat lockdowns, traffic ("Traffic... blocks runners"), a fall from a ledge (the Tier 3 grapple "yank a mark off a ledge"), the Tier 3 snare. The doc has no rule on whether this is the player's fault. Proposal 1 says only that killing one "is a failed contract".
- Players are told lethal is "first-class" (Decisions, Combat), but one wrong blaster shot on an alive-only mark in a crowd fight now means zero pay plus escape-fee-style penalties. No safe-fire rule, no "mark is downed, not dead" state, and no warning on the board (is the term shown before accept?).
- Story contracts: Brask names the client, Tamsin Kell reveals Teodor offered Ren himself, Pryce reveals the navigation core. If any story mark is kill-only, or the player kills one that is alive-only, the reveal and the story chain have no fallback. No terms are given for the five story marks or for hidden warrants. Bargaining marks (existing "way into a sealed area", "a lead on another mark") are also dead if the mark is killed.
- The mark's "Evaded" and "bolt" fairness rules cover only capture. Nothing tells the player in-fiction which terms apply to the mark they have verified (decoys are scanned before terms matter).

**Source.** Proposal 1; "A dead mark pays 50%"; "The payout is quoted alive and dead"; Combat: "Lethal and non-lethal are both first-class"; Deliver phase; Story contracts list.

## 3. Assigned-contract timer is undefined for pause, menus, loading, stacking, and level access, and it conflicts with the existing hunt length (BLOCKING)

**Problem.**
- Timing does not fit: one bounty takes "about 8–15 minutes", while a new assignment arrives every 18–24 real minutes and counts as a day. Day 3 therefore lands about 54–72 real minutes after assignment and the rival hunter at roughly 72–96. A story contract, an organisation infiltration ("Case it" scouting is slow by design), or a Locate phase with decoys can legitimately run longer than that. The slow approaches the design promotes ("Case it", patrol loops, shift changes) are now punished with a 10% fee.
- Stacking: a new assignment every 18–24 min, with each assignment on its own escalation clock, means 2–4 overlapping assigned contracts at once. The doc never says whether there is a cap, whether new ones are skipped while one is open, or whether the player may refuse.
- "In-game day" is used as the clock but the game has no in-game day anywhere else in the doc. Nothing says whether the clock runs during pause, menus, dialogue, lifts or transit rides, the ship hub, or while idle or AFK. An idle player accrues fees or auto-failures at no cost to themselves unless fees are capped, and an AFK player can also lose contracts.
- Access: assigned contracts can name a mark on a level Ren has not unlocked, or an organisation contract needing a rank Ren lacks (Rank gates "organisation contracts"). No rule says assignments are drawn only from unlocked levels and rank.
- Day 3 text: "if we have the contract completed by another hunter this will classify as a failure". The rival's capture/kill rule is repeated with Proposal 1's terms: if the Ledger assigns an alive-only mark and the rival kills them, is that a failure on the rival's side, too? Not said.
- Existing rival-hunter AI "can steal the capture" at any time. It is unclear whether the Proposal 5 rival is the same agent, whether it exists in the world before day 3-4, and whether Ren can kill or capture the Ledger hunter (the Ledger is also Ren's debtholder: lethal on a Ledger hunter has no stated Standing consequence).
- "Finishing an assigned bounty fast moves the game along faster" has no defined effect, so the reward for speed is unspecified and cannot be tested.

**Source.** Proposal 5; "One bounty takes about 8–15 minutes"; the Case it / Ghost it text; Rival hunter row of the AI table; Rank table.

## 4. Freedom barter contradicts the existing bargain rules and creates an item exploit (MAJOR)

**Problem.**
- Direct contradiction: the doc currently has marks "who bargain" for money, a lead, or a way into a sealed area, and "letting a mark go for their bribe pays the bribe but costs Ledger Standing"; "Money in" lists bargains. Proposal 4 replaces this with item-only payment and "most marks never offer". The AI table still says the Mark "bargains when cornered" with no restriction, and the Capture phase lists money/lead/access. These are not reconciled.
- Standing target: the proposal says Standing "with the organisation", but street marks have no organisation, and the existing rule costs Ledger Standing. Which Standing falls for a street mark?
- Failure stacking: a freed mark is a "failed capture" that "adds to the debt". But the existing failure rule already charges an escape fee (25% of quoted pay) and moves the file to a harder tier. Is the barter-free failure charged both? Is the debt add the same 25% or the 10% from Proposal 5? Not specified.
- Exploit: a "unique piece of kit" has no stated rules for resale. If sellable (fences: "fenced loot"), repeated freeing converts debt into item value. If the returning mark (harder tier, new look) bargains again, either another unique item is created, or the same one is created twice. Does a given mark offer an item only once? Is the item generated on a table, or hand-authored?
- Can the player decline to offer-check before attacking (no "peek at the offer" rule)? "Some marks stop and bargain" is the only tell, so it cannot be told in advance whether freeing is worth the debt.

**Source.** Proposal 4; Capture phase: "Some marks stop and bargain, offering money, a lead..."; Pay rules: "Letting a mark go for their bribe..."; Failure paragraph; AI table Mark row.

## 5. Failure penalties stack with no floor, ceiling, or recovery path, so the debt can grow faster than income and the game becomes unwinnable without saying so (MAJOR)

**Problem.** Three new debt/fee sources (kit cost, 10% failure fees, barter-failure debt adds) now sit on top of the existing escape fee (25% of quote), Heat bribes, medical, bike upkeep and ammo. The doc says the climb is gated by paying tranches in credits, and "Interest: None for now... if the climb feels too relaxed". With the new rules the climb is already pressured by assigned-contract failures. There is no stated cap on debt, no minimum tranche payment, no rule for a negative credit balance (can the player pay the fee, and what if they have 0 credits?), no bankruptcy or arrest state, and no "pity" contract. Specific soft-lock: Enforcers' arrest at max Heat already costs a fine and the bounty, on top of the failure fee. A player who cannot afford the next tranche and whose assigned contracts fail faster than they can clear them has no way to recover, since the board is the only income. On Foundation the board is cheap (₡150–600) while each failure now costs a percentage of an assigned, possibly higher-value, contract. "Recoverable through play" is claimed only for the Standing hit, not for debt. The Interest line also now reads as inconsistent: fees that raise the debt behave like interest, yet the doc says "None".

**Source.** Proposals 3, 4, 5; Failure paragraph; Money out list; "Interest. None for now"; Enforcers row ("you pay a fine and lose the bounty").

---

**Cross-cutting note.** Proposal 2 ("you will kill or capture whoever we tell you to") is consistent with Proposal 1 only if kill-only and alive-only terms are real. The existing text still describes the Ledger giving only a visor, a snare and a handler (non-lethal gear), so a first kill-only contract may be impossible with the starting kit, and no gear is specified for the first dead-only mark.


## Round 2 — Cross-examination

### 1. CONFLICTS

**Systems Designer #3 (organisation contracts alone clear every tranche) vs my #5 (unwinnable debt spiral).** Systems says the economy is too easy: two organisation contracts clear a tranche and street work becomes filler. I say it can spiral with no recovery. Both can be true, and that is the point. The economy is bimodal. A player who can ghost organisation contracts is over-paid, and a player who cannot is on a failure treadmill with 25% escape fees, 10% timeout fees and debt adds. Systems' fix of capping street bounties or adding organisation cooldowns would worsen my soft-lock. The floor must be set first. Add a no-fee tutorial-grade street bounty, or a hard cap on debt added by failure, before anyone tunes the ceiling. Systems also says Proposal 5's 10% fee is cheaper than the 25% escape fee for the same loss. I disagree that this is only a tuning gap. It is an exploit. A player who wants to shed a hard assigned mark takes the cheaper 10% timeout instead of risking a 25% escape fee. The rule rewards doing nothing.

**Player Psychologist #4 (freedom barter is a trap players will refuse) vs my #4 (item exploit).** The Psychologist expects the barter to be ignored because the penalty is certain and the reward unknown. I expect it to be farmed, because a unique item with unstated resale rules, plus a returning harder-tier mark who may offer again, is a repeatable conversion of debt into value. These conflict unless the item is unsellable, which the doc does not say. I hold my position for any min-maxing player. The Psychologist's "trap" reading holds only for the first-time player. The doc needs one rule, "one offer per mark, item is non-sellable", and that fixes both readings.

**Business Analyst #3 grades the proposals MAJOR "because reversible".** I disagree. My #1, #2 and #3 are BLOCKING because the proposals contradict the base text, and the doc itself says "where they conflict, the proposal wins". Reversibility is no defence when the document as written is already incoherent. A QA team given this spec cannot write a single test case for payout.

### 2. CONNECTIONS (visible only by combining lenses)

- **My #3 (undefined clock) plus Feasibility #3 (no timekeeping model across World Partition, save/load).** Neither of us alone sees the exploit. Without a defined clock behaviour on save and load, a player can save-scum the escalation. Save before day 3, reload, and the fee never fires. Or the clock runs in menus and a player alt-tabbing pays the fee. An off-screen rival resolving "while Ren is on another level" also has no deterministic outcome to test. A replay or reload could change who gets the mark. The clock needs a persisted tick count, an explicit rule for pause, menus and load screens, and a seeded rival result.
- **My #2 (alive-only kills from uncontrolled causes) plus Narrative #1 (kill mandate hollows out Ren's choice).** Narrative treats the kill mandate as a character problem. Combined with mine, there is a worse case. A mandated kill on a story mark who also holds a plot reveal (Tamsin Kell's, Pryce's) has no branch if the mark dies by accident or if the player kills an alive-only story mark. The story chain can dead-end. Narrative's fix (give kill marks narrative weight) needs the QA fix too: story marks are alive-only or "downed, not dead".
- **My #1 (kit debt breaks tranche math) plus Psychologist #5 (debt figure that moves silently erodes trust).** Together: the HUD must show total owed and next tranche separately, or the player cannot verify the numbers I say the doc cannot answer. This also gives a test oracle.
- **Narrative #4 (navigation core contradiction) plus my #2 (story marks and terms).** Contract 4 says Teodor spent the core on passage, yet Contract 5 has the Ledger hand over a ship with the stolen core. If Pryce, who reveals the core's whereabouts, dies, there is no fallback for reaching the ending. The ending is soft-lockable by one kill.
- **Feasibility #4 (three fee types, one data model) plus my #5.** Escape, failure and release fees should be a single `FailureFee(quote, cause)` table. That also gives QA one place to cap total added debt.

### 3. REVISIONS

- **Upgrade #4 (barter) from MAJOR to BLOCKING if items are sellable or unique-generated.** Three colleagues (Systems #5, Psychologist #4, Narrative #2) independently found the same contradiction with the base bargain text, so it is not a corner case. The item-resale exploit is mine alone and is serious.
- **Downgrade none, but narrow #3.** I over-claimed on "idle player accrues fees". The doc says escalation runs on in-game days, so it is the clock model that is undefined, not necessarily the idle penalty. The real defect is the missing pause, save and stacking rule.
- **Withdraw my cross-cutting note about starting-kit lethality (partially).** Psychologist #5 and Narrative #1 show the issue is wider than missing lethal gear. The first kill-only contract can arrive on day 1 under Proposal 2 regardless of kit, which makes it a missing-onboarding and terms-visibility problem, not just a gear gap.
- **Add a new finding from Systems #1.** Proposal 5 states "finishing fast moves the game along faster" with no defined effect. I mentioned it in passing. It is untestable and should be its own MAJOR: no acceptance criterion exists.
