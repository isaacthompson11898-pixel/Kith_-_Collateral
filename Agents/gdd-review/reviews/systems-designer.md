# Systems Designer — Round 1

Scope: core loop, progression, pacing, economy. The "Proposed changes under review" section is treated as part of the design and wins where it conflicts with the earlier text.

## 1. The assigned-contract clock breaks the infiltration approach and the pillar it supports. BLOCKING

**Problem.** Proposal 5 adds a Ledger contact every 18-24 real minutes (one in-game day). Each contact assigns a bounty. A rival hunter is sent after 3-4 in-game days, which is roughly 54-96 real minutes. Nothing in the document ties this clock to how long the hunt phases and approaches take.
- A street bounty takes 8-15 minutes. At one assignment per about 21 minutes, assigned work alone takes 40-70% of play time, before board work, hidden warrants or repeatable contracts.
- Pillar 3 and "Case it" ask the player to scout patrol loops, shift changes and vents before going in. That is slow by design. If an assigned contract is an organisation contract, the escalation (Day 2 nag, Day 3 fee warning, rival hunter) runs against the scouting the game asks for.
- Proposal 5 also says the player can "do other tasks freely". The clock makes every other task a cost, so the freedom is nominal.
- The assignments arrive on a timer whether or not the last one is finished, so unfinished contracts stack. The document never says whether escalation is tracked per contract or globally, or whether the 18-24 minute contact pauses while one is open.
- "Finishing an assigned bounty fast moves the game along faster" is undefined. There is no speed reward, no time-based tranche or story gate, and no definition of "faster".

**Source.**
- Proposal 5 as a whole.
- "One bounty takes about 8-15 minutes."
- "Three approaches" and Pillar 3.
- The document has no day or time system at all, apart from shift changes in the guard AI. It does not say whether the clock runs in menus, on the hover bike, in chases, or while ghosting.

**Needed.** Define the in-game time model. Decide whether assigned contracts exempt or scale for organisation contracts. State what "faster" earns.

## 2. Debt is now mutable, but the tranche structure is still fixed at ₡60,000. MAJOR

**Problem.** The original design has one debt of ₡60,000 in five fixed tranches (6/9/12/15/18k). The proposals add several sources of debt.
- The starting kit is added to the debt (proposal 3).
- A freed mark "adds to the debt" (proposal 4).
- Failed assigned contracts add a 10% fee (proposal 5).
- An escape costs a 25% fee, and Enforcer arrest costs a fine.

None of these say which tranche absorbs the added amount, whether the Level 1 tranche is still ₡6,000 when the kit is added, or whether the fifth tranche grows. They also give no base for the 10% (quoted pay, or the tranche?) and no amount for the kit or the freed-mark penalty.

The result is an unstable system with no stated limit.
- Failure fees are paid out of credits and also add to debt, which is a double charge.
- The Ledger gives cheaper gear and fee waivers only through Ledger Standing, and Standing falls when you fail. Failure therefore raises costs and lowers earnings together.
- The rival-hunter failure (10%) is cheaper than an escape (25%) for what is mechanically the same loss, a mark who gets away.
- The document says "Interest: None for now. The design leaves room to add interest later... if the climb feels too relaxed." Failure-driven debt growth is already interest in effect, and nothing says that.

**Source.**
- "Bounty board, debt and economy": the tranche table and "Interest. None for now".
- Proposals 3, 4 and 5.
- "Failure. ... You pay an escape fee scaled to the bounty."
- The Standing track ("Ledger: cheaper gear, fee waivers").

**Needed.** Define the debt ledger: total owed, how tranches are re-cut, caps on added debt, and one failure-fee model for escape, timeout and release.

## 3. Organisation contracts alone clear every tranche, and the stated 5-10x ratio fails on upper levels. MAJOR

**Problem.** Take the tranche table at face value.
- Level 5 needs ₡18,000. The street range is ₡2,000-4,000 and the organisation range is ₡8,000-12,000, with one or two contracts available. Two organisation contracts clear the tranche without any street bounty.
- Level 1 is ₡6,000. At an average of about ₡375 per street bounty, that is 16 bounties, or about 3 hours at 11.5 minutes each. Two or three organisation contracts at ₡2,000-3,500 do the same job in a fraction of the time.
- The total target of 8-10 hours across five levels, about 1.7 hours per level, does not fit that street grind plus gear spending. It does fit the organisation-contract route.
- Street bounties, the "lots of them, quick" crowd-reading content that Pillar 1 is built on, therefore become filler after level 1.
- The text says organisation contracts "pay 5-10 times a street bounty". The table gives about 6-13x at Level 1 but about 3-4x at Level 5 (₡8-12k vs ₡2-4k). The text and the numbers disagree.

Gear is the other sink in "credits are always split between the debt and your kit, and that split is the core progression decision". The document gives no gear prices anywhere (the tier table lists capabilities only), so that decision cannot be evaluated. With the starting kit now counted as debt, the split is even harder to read.

**Source.**
- The tranche table.
- "Organisation contracts" (5-10x).
- "Scope" (8-10 hours).
- "Progression and gear" and the gear tier table, which have no costs.
- XP and rank thresholds are also missing, though rank gates gear (1/4/7) and organisation contracts.

**Needed.** Add gear prices and an XP/rank curve. Reconcile the pay ratios. Decide whether street work should still matter after level 1, for example through board caps, higher street scaling or an organisation-contract cooldown.

## 4. Alive/dead terms conflict with the pay rules, the chase and the "lethal is first-class" claim. MAJOR

**Problem.** Proposal 1 makes some marks alive-only (kill = failed and pays nothing), some dead-only, and the rest either. The earlier rules assume every mark can go either way, so several rules no longer work.
- The Brief quotes "payout alive and dead" for every bounty, and "dead pays 50%" is universal. Both need a per-contract term.
- An alive-only contract punishes accidental death during the chase. The Tier 3 grapple yank "off a ledge", tackles on rooftops, crowd collisions and Heat-driven Enforcer interference can all kill a mark. The player has little control over those moments in the chase the game calls its set piece.
- On a dead-only contract the capture side collapses. Snares, the "capture with no Heat +15%" bonus, bargaining and "Some marks stop and bargain" no longer apply.
- Lethal is called a first-class choice, but it pays 50% and raises Heat faster. It is strictly worse unless the contract forces it. Proposal 1's dead-only marks fix that only on those contracts, and the ghost bonus (+30%) is not defined for a kill.
- Proposal 2 ("you will kill or capture whoever we tell you to") makes the contract term decide the approach, not the player. That is a different loop from "Every approach is valid, and each pays out differently".

**Source.**
- Proposal 1.
- "Pay rules" and "Combat: Lethal... A dead mark pays 50%".
- "Brief" and "Capture".
- Pillar 2.

**Needed.** Define what happens on an accidental kill (a fail with a fee, or the 50% payout). Set pay ratios for dead-only contracts and give the lethal route its own upside, so it does not depend on the contract flag.

## 5. The new freedom barter replaces credit bargains but leaves old rules in place and creates a gear side-door. MINOR

**Problem.** Proposal 4 says freeing a mark is a failed capture that adds debt and lowers Standing, and the reward is an item. The earlier text still says the opposite in several places.
- "Pay rules" says letting a mark go "pays the bribe but costs Ledger Standing".
- "Money in" lists "bargains (a mark buys their freedom)".
- AI and capture say "Some marks stop and bargain, offering money, a lead on another mark or a way into a sealed area".
- The Standing track says Standing is earned "by delivering or freeing marks, bargains", while the proposal says freeing lowers Standing.

Unique items also bypass the rank and credit gates on gear tiers (rank 1/4/7). Nothing says whether a bargained item can exceed the tier the player has unlocked, or whether it counts toward the balance pass. "Most marks never offer" also reduces a decision the design wanted frequent to a rare event, so it adds little to the economy.

**Source.**
- Proposal 4.
- "Pay rules", "Money in", the Capture phase, the Standing track and the gear tier table.

**Needed.** Remove or rewrite the conflicting lines. Decide whether bargain items are capped at the player's tier.

## Round 2 — Cross-examination

### Conflicts

**Player Psychologist #1 overstates the fee, and that changes which fix is right.** The Psychologist says a 10% fee on a "₡2,000+ assigned contract is roughly 2-10 street bounties of income lost". The arithmetic does not hold. 10% of ₡2,000 is ₡200, which is less than one street bounty (₡150-600 on Foundation). The fee is a rounding error against a ₡6,000 tranche. The real cost of an assigned-contract failure is the lost payout, because the rival hunter takes the mark, not the fee. So the clock's money penalty is weak while its time pressure is strong. That is the reverse of what the Psychologist and Adversarial QA (#5) describe, where fees drive a debt spiral. My own #2 leaned the same way ("failure raises costs and lowers earnings together"), so I am correcting myself here. The debt spiral is real only through Standing loss (gear prices and fee waivers) and the unquantified "adds to the debt" lines in proposals 3 and 4. The 10% fee is not the driver. The Psychologist's fix of cushioning fees would therefore do little. The fix is to define the debt ledger and say what the clock actually costs, which is the mark.

**Adversarial QA #3 treats stacking as a bug; I would treat it as the design decision to make.** QA expects 2-4 overlapping assigned contracts. That follows from "a contact every 18-24 minutes" only if assignments are not paused while one is open. The document does not say, and it is the single choice that sets the whole difficulty. With a cap of one open assignment the clock is a soft deadline. With no cap it is an unbounded queue. I would rank this above QA's pause/AFK edge cases, which are tuning details once a cap exists.

**Business Analyst #3 calls the timer MAJOR "because it is a proposal and reversible before M1". I disagree.** Reversibility changes the cost of fixing it. It does not change the damage if it ships unchanged. Proposal 5 also writes the pacing assumption into the economy (see the next section), so it is hard to remove cleanly. I keep it BLOCKING on design grounds, and I agree it is cheap to settle now.

### Connections

**With Feasibility Lead #3 and #4 (no timekeeping model, data schema).** Feasibility says the clock needs a day/night system and off-screen state. I add the economic consequence. The doc's tranche pacing (8-10 hours across five levels) was never derived from a time model, so the "in-game day" is the only number that could tie progress to time. Once the 18-24 minute cadence exists, it silently becomes the real pacing law. Hours of play, number of assignments and number of tranches are now linked, and none of them is set. If the clock is built, the schema needs one time unit and one cadence parameter, and the tranche table should be re-derived from them. Otherwise the balance sheet Feasibility fears reopening gets reopened twice.

**With Narrative Critic #3 (the clock has no story reason, "Interest: None for now").** Together our findings show the clock is standing in for interest. The Ledger gains nothing from speed unless the debt grows with time, and the doc says it does not. The cleanest resolution combines both lenses. Make delay cost something the Ledger actually cares about, for example a capped, visible per-day carrying charge on the open tranche, and drop the per-contract nag ladder. That gives the fiction a reason (Narrative) and one fee model (my #2). It also removes the "what does faster earn" gap in my #1, because speed then saves money.

**With Narrative Critic #1 and the kill-only marks, plus my #4.** A mandated kill is a systems problem as well as a character one. Kills raise Heat faster. A kill-only contract therefore forces the player into the Heat/Enforcer pressure the rest of the doc treats as a penalty for choosing lethal. A mandated kill needs its own Heat rule, such as no Heat for a contracted kill. Without one, the Narrative question (what does Ren feel) and my question (why does a required action cost extra) have the same answer: the contract term must override the lethal modifiers on pay and Heat.

**With Business Analyst #2 (no cut line) and my #3.** I found that organisation contracts clear every tranche and street bounties become filler after Level 1. The Analyst asks what is decorative. Combined, the answer is concrete. Either street bounties are cut to a Level 1 teaching role, which saves content work, or they are retuned to matter. The design must pick one. Leaving both in means building two content streams where one is dominant.

**With Adversarial QA #4 (barter item exploit).** QA's resale question affects my #5. If a bargained item can be fenced, it is a third money source outside the tranche math. If it cannot, the barter has no economic value and the Psychologist is right that players will refuse every time. That strengthens my case for deciding resale and the gear-tier cap together.

### Revisions

- **#1 (assigned-contract clock): keep BLOCKING.** Four reviewers independently found the same defect (Psychologist #1, QA #3, Feasibility #3, Narrative #3), which confirms the finding. I add one correction to its basis: the pain is the lost mark and the time pressure, not the money.
- **#2 (mutable debt): reframe, keep MAJOR.** I withdraw the "double charge" claim, since the proposals do not actually say whether a fee is paid from credits, added to debt, or both. I keep the core point. Added amounts have no tranche or base, so the system has no stated limit. QA #1 states the tranche question more precisely than I did ("fixed amount or share of the current total"), and I adopt that wording.
- **#3 (organisation contracts clear every tranche): keep MAJOR, upgrade the fix.** The Analyst's cut-line argument says the missing gear prices and XP curve are a first-playable blocker, not just a documentation gap. I would tell the team to write them before M1, since M1 is the go/no-go.
- **#4 (alive/dead terms): keep MAJOR, but add one item.** QA #2 notes that story marks and hidden warrants have no terms, and that the first kill-only contract may be impossible with the non-lethal starting kit. I had not caught either. Both belong in the fix list.
- **#5 (freedom barter): keep MINOR.** QA's resale and repeat-offer exploit raises its stakes somewhat but does not change that it is a contained, optional feature. It stays below the clock and the debt model.
