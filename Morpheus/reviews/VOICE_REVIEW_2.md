# Voice Review 2: the story-arc restructure

21 Dec 2026 · Second review, by a reviewer agent specialising in local LLM dialogue, game logic and story writing. Scope: `VOICE.md` §0, `Story.h`, `Story.cpp`, `Voice.cpp`, and the six storyboards in `data/voice_runs/`. Line numbers refer to the commit this file was added in.

## 0. Verdict

The restructure helped where it constrains the model most. Lines with a required fill-in and a narrow job are often usable, for example:
- bribe: "₡213, hunter. I've got nothing but that."
- refusal: "I don't sell out my own. Sev Sallow is one of mine."

Free-form slots are still poor: crowd `spots_ren`, the mark spotted, requester aftermath and kin. The shippable rate rose only from about 10 % to about 15–19 %. The larger finding is that **the branch wiring does not yet make a game**. Leads are never wrong, refusals cost nothing, fetches are free, and an accepted contract opens on an Accept that fails.

## 1. Shippable rate (every printed line rated)

The ratings are:
- **S:** ship as-is.
- **W:** weak (flat, near-copy, awkward).
- **X:** wrong (role slip, wrong pronoun, wrong stance, invented, word salad).

This is one reviewer's judgement.

| Model | Lines | S | W | X | S in arcs | S in barks |
|---|---|---|---|---|---|---|
| 1.7B Q8 | 119 | 18 (15%) | 36 (30%) | 65 (55%) | 15/77 | 3/42 |
| 1.7B Q4 | 110 | 17 (15%) | 30 (27%) | 63 (57%) | 14/74 | 3/36 |
| 4B Q4 | 124 | 23 (19%) | 63 (51%) | 38 (31%) | 19/79 | 4/45 |

The 4B's real gain is in **wrong** lines: about 31 % against 55 %, not in shippable ones. If an approver reviews the lines, the 4B roughly halves their rejects.

1.7B Q4 is no faster than Q8 on this CPU and is worse, so drop it.

## 2. Story quality and game logic

**Coherence.** Read along a path, the arcs have a shape: ask → leads → chase → cornered → outcome → reaction. They don't yet read as stories:
- All the arcs sampled are "justice / theft", so the theme system is untested.
- The theme never shows in a line.
- Aftermath doesn't recall the stake: Yara was robbed, but her capture reaction is "You're lucky they didn't kill you."

**Intent and stance.** The stances land on the witness and bribe nodes. They often miss elsewhere:
- **Begs** comes out defiant.
- **Runs** comes out as a mutter.
- **Relieved** comes out as captured: "The Ledger's got me now."
- **Requester cold** claims the kill.

**Wiring problems:**
- **The requester is also a witness.**
- **The last "Ask someone else" leads to the mark.** A refusing witness hands Ren the mark anyway.
- **A stale lead to the wrong level still finds the mark.**
- **Accepted contracts open at the hook with an `[accept]` branch that fails.**
- **cornered ↔ bargain is an endless loop.**

## 3. Worst failure patterns left

1. **Wrong pronouns for the mark.** About 10 cases. The prompt only carries the speaker's pronouns.
2. **Vocabulary salad from the prompt's style-word list.** For example: "board" appears in about 1 in 5 lines; "Water's too heavy. Can't lift the board."
3. **`spots_ren` ignores the hunter.** These barks are mostly weather reports.
4. **Vocative misuse of a fill-in.** "I'm nobody, {victim}. Keep walking."
5. **He and you mixed up when speaking to Ren.** Recognise facts are in the third person.
6. **Role slips caused by the intent's wording.** "{mark} is one of yours" → "You're one of mine"; "The hunter took your money" → "You owe me".
7. **Fact and example glued together.** These pass the exact-copy check.
8. **Double punctuation passes.** ".!"

## 4. Code bugs (verified by reading)

- **The requester can be a witness.** The witness exclusion set holds only the mark.
- **Accepted contracts still get the hook and Accept branch.**
- **`ApplyBranch` sets `next` before the action.** A failed action still reports a next node.
- **Every Track goes to `spotted`.** `Lead::wrong` is never read, so stale, unsure and wrong leads have no consequence.
- **The trade good test is always true.** Every greedy witness trades, even when nothing is dear.
- **The node after a trade is always "tells".** This holds even if that witness's lead is stale or wrong.
- **Fetch conjures stock for free and always succeeds.**
- **The mark's pronouns are not in the prompt.**
- **Intents and facts in the second person cause role slips.** Aftermath facts carry no outcome.
- **The premise gives every witness the mark's true level.** It contradicts a stale `{where}`.
- **`Copied` catches exact matches only.** Only the final character is checked for punctuation.
- **There is a dead `branches.clear()`.**

## 5. Next changes, ranked

1. **Fix the game wiring.**
   - Exclude the requester from witnesses.
   - Enter Accepted arcs at the first search node.
   - Wrong leads go to a "cold trail" node that costs time.
   - The last witness gets no free path to the mark.
   - Fetch consumes something and can fail.
   - Make the bargain one-shot.
2. **Put the mark's pronouns in the prompt.** Reject lines whose pronouns mismatch.
3. **Rewrite intents and facts so they can't slip.**
   - Use third-person relations.
   - Give aftermath nodes outcome facts.
   - Make recognise facts second person.
4. **Remove the style-word list.** Reject vocative fill-ins and double punctuation.
5. **Template the slots that don't work:** `spots_ren`, `mark.spotted`, `requester.*`. Generate only witness, refuse, trade, cornered, bargain and kin.
6. **Add cheap stance checks per kind.** Then add a 4B judge pass offline.
7. **Catch near-copies.** Use sentence-level overlap, plus cross-node dedup.
8. **Widen the test set.** Use one seed per theme, and keep human S/W/X labels as a regression gate.

## 6. Model per hardware tier

| Tier | Choice |
|---|---|
| **Low:** 4-core CPU, no GPU, UE running | Templates by default. 1.7B **Q8** only for the constrained arc slots, behind the approver. Never Q4_K_M. |
| **Mid:** 6–8 cores or a small GPU | **4B Q4** for arc nodes. About 3 min per arc, which is fine because lines are written while Ren is away. Crowd barks stay templated. |
| **High:** 8 GB+ GPU | 4B at Q8, or try an 8B. Nothing supports shipping unapproved lines at any tier yet: even the 4B is about 31 % wrong. |

All speed figures were measured without UE running. Re-measure with the game loaded.
