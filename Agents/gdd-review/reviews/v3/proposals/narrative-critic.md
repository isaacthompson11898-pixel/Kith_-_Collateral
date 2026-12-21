# Narrative Critic — fix proposals

## Disputes
- **NC-D1 Downed state:** 30 s timer, shown on the tag. At 0 the mark gets up at 25% health and flees (Chase resumes). While downed, only Ren can bind, execute or deliver. Rival hunters ignore downed marks; they can still take a Free mark. Rationale: the timer forces a decision, and an unstealable downed mark keeps the state a player choice, not a race.
- **NC-D2 Fees past the 20% cap:** the cap is a running total per tranche and resets when the tranche is paid. Overflow is waived, with no Standing hit. The fail screen shows "Fee ₡X · waived ₡Y". The handler line changes to "Cap reached. This one is on the house." Rationale: it adds no new currency, and the waived line keeps the Day 3 threat honest.
- **NC-D3 Ledger clock in M1:** in, as a cheap roll. One assigned contract is offered at 20 min, one active at a time. The clock pauses during Chase and infiltration. The Day 1-3 handler lines play and the Day 3 timeout fee (10%) applies. The rival-hunter spawn is cut; the fee lands from a timer at 4 in-game days. Rationale: it is the only hunt pressure, and it costs one timer and three strings.

## Lane fixes
- **NC-1 Terms on the board card and tag.** Rule: every board card and handler message shows a terms icon plus text (ALIVE ONLY / DEAD ONLY / EITHER), both quoted payouts, and the failure fee in credits (25% of quoted pay). The HUD tag keeps the icon. Dead-only: 100% pay on execute from Downed or Bound, 0 on delivery alive. Closes: terms not visible, dead-only mark undefined.
- **NC-2 Handler lines tied to state.** Rule: Dex's lines fire on state changes, each at most once per contract, with a 20 s cooldown. Triggers: Downed ("Down. Bind or finish, your call." The text follows the terms), Bound, Escape (names the fee), Day 1/2/3 clock lines. Day 3 states the exact fee. Closes: handler is flat text, with no player prompt for Downed.

done
