# Review: Morpheus Voice (NPC barks through a swappable model)

21 Dec 2026 · Reviewer: AI/LLM systems, game logic, story and character voice · Scope: `VOICE.md`, `Voice.h/.cpp`, `tools/morpheus_voice.cpp`, `tools/voice_run.py`, the `Voice_*` tests, and every line in `data/voice_sample_qwen3-1.7b.txt`. Review only. No existing files were changed.

## 0. Verdict

The architecture is right. "The sim decides, the model only phrases", lines written away from Ren and cached, the game working with no model at all, a backend interface plus profile, and determinism kept out of the model's reach. These are the correct bones for a swappable local model. Keep all of them.

The text test is honest, but its headline number flatters it. "66 % of lines passed" means "66 % got past the checks". I read all 125 passing lines. About **1 in 10 is shippable as written**. About **half are wrong** in a way a player could notice: a role slip, an invented fact, a witness who gives no lead, a fleeing mark who threatens to fight. The validator can't see most of these, so under mode B nothing stands between those lines and the player.

None of this rules out a 1.7B model for barks. It means the model has been given too much freedom for its size. The fix is to move more of the line into the sim's hands: the sim supplies the fact as a fill-in (`{mark}`, `{where}`, `{bribe}`), the model writes only the frame around it, a few approved examples per slot set the voice, and the checks require the fill-ins. Section 7 sets out a style guide and example barks for that.

**Blockers.** These block shipping mode B, not further testing:
1. The witness slot doesn't deliver leads (section 3.1).
2. The card's second-person facts cause role slips, and VOICE.md's next step 2 would make this worse (section 2.2).
3. There are two open canon conflicts that only Isaac can settle: Ren's pronouns, and the L0 line on approving dialogue. A third issue follows from L0: protected cast are being generated (section 4).

---

## 1. What the sample actually shows

### 1.1 My read of the 125 passing lines

I rated each passing line in `voice_sample_qwen3-1.7b.txt` as one of:
- **Ship:** usable as written.
- **Weak:** harmless but generic or flat.
- **Wrong:** a player could catch it as false, out of character or wrong for the moment.

This is one reviewer's judgement, so treat the split as approximate. The direction is not in doubt.

| Persona (role) | Passed | Ship | Weak | Wrong |
|---|---|---|---|---|
| Sev Sallow (accepted mark) | 20 | 2 | 7 | 11 |
| Yara Corden (sworn avenger) | 12 | 0 | 4 | 8 |
| Wren Wickford (witness, mark's friend) | 3 | 0 | 2 | 1 |
| Yara Oster (witness and requester) | 10 | 0 | 3 | 7 |
| Eno Eskley (witness) | 11 | 1 | 3 | 7 |
| Rhea Morne (witness) | 10 | 1 | 4 | 5 |
| Mara Ivelholm (witness) | 3 | 0 | 3 | 0 |
| Nell Ostne (witness, posted contract) | 11 | 3 | 3 | 5 |
| Nadia Gorer (witness, posted contract) | 9 | 0 | 6 | 3 |
| Oro Torholm (witness) | 14 | 2 | 5 | 7 |
| Emre Eskric (witness, posted contract) | 11 | 1 | 6 | 4 |
| Lusa Ashik (witness, posted contract) | 11 | 2 | 2 | 7 |
| **Total** | **125** | **12 (10 %)** | **48 (38 %)** | **65 (52 %)** |

That is **12 shippable lines out of 188 generated (6 %)**. The run had 48 slots, so it filled roughly one slot in four with a single good line.

### 1.2 Failure types the checks miss (all quoted lines passed)

| Type | Example (sample file line) | Why it's wrong |
|---|---|---|
| Role slip | `I've got a contract on you, Sev. You hear me?` (19) — said by Sev, the mark | Echoes the card's "There is a contract out on you" back at the listener |
| Role slip | `I let Hale go for a bribe. You're the one who got him.` (21) | The mark claims Ren's deed |
| Role slip | `Wren's your friend, but you don't care.` (22) | Wren is Sev's friend, not Ren's |
| Role slip | `You think you saw Sev Sallow? I've been chasing shadows myself.` (179) | The witness reads the card's "You think you saw…" aloud as a question |
| Role slip | `You sure you saw him?` (210), `I'll find him before he finds me.` (160) | The witness acts as the hunter |
| Invented fact | `You got my sister killed, Ren. You got my friend killed.` (24) | The card says "Someone close to you was killed by Ren Vale", and Sev's friend Wren is alive |
| Invented fact | `The Enforcers sent him a message.` (112), `The Undertrack's got a new boss.` (153), `The Freightline Union's got a new leader.` (168) | Claims about factions that aren't on any card |
| Invented fact | `I swear, if I ever see Sev Sallow again, I'll gut him alive.` (83) | Eno has no grievance with Sev on his card |
| Heard becomes saw | `I seen him kill Ulla Veyden. He was a good shot.` (75) | The card says she *heard* it. She is also afraid of Ren, yet admires the shot |
| Contradicts own card | `He left Ilse Torton for a bribe. I heard he killed her.` (74); `He took Hale Morik alive.` (110) when the card says Ren let Hale go | |
| Contradicts own sighting | `Sev Sallow's probably lurking in the Undertrack.` (103), an idle line | Rhea believes Foundation. The contradiction check only runs on the Witness slot |
| Wrong for the moment | Flees: `I'll make sure he knows who I am.` (16), `I'll kill him if he comes near me.` (18) | These aren't fleeing lines |
| Wrong for the moment | Bargaining: `I'll kill you if you don't let me go.` (26) | No offer, no `{bribe}` |
| Wrong for the moment | Ambush: `I saw Rhea Sallden alive.` (43), `Nadia Rookden took someone close to me.` (44) | A sworn avenger recites card facts, aimed at the wrong person |
| Absurd | `Nadia took someone close to me. I don't know who.` (31); `Bex's got a new badge, but I don't know who that is.` (33) about her own workmate | The vague phrasing "someone close to you" and bare names invite this |
| World error | `I've seen him take a lot of shit from the Enforcers.` (62) from a Foundation resident; `The Enforcers don't take kindly to debt.` (53) | GDD:146 and PLAN.md:44 say there are no Enforcers below the Docks |
| World error | `He's probably sniffing around the Ledger.` (60), `I know he's not in the Ledger.` (161) | The Ledger is a syndicate, not a place |
| Sameness | Eno, spots_ren: `Yara's got a new client, I swear.` / `Rhea's…` / `The Ledger's…` / `The Enforcers'…` (87–90) | One template four times. "X's got a new Y" appears 55 times, on 39 of the file's lines |
| Cross-persona duplicate | `I see you. You're not the first to walk this way.` (137 and 170) | Two personas, the same line |
| Cliché | `eyes are sharp, like a blade` (37, 141, 174), `a smile that's a knife` (175), `a knife in the dark` (207), `he's a ghost in the system` (143), `he's not just a man—he's a threat` (163) | Generic thriller voice, not Mirethe |
| Off-tone | `I'll get you a coffee. You're worth it.` (154), as an idle line where "Ren is not involved" | |

The good lines show the target is reachable:
- `I'll never get another meal without a bribe.` (104)
- `The ledger says I owe them a fortune, but I'm still alive.` (203)
- `The Ledger's got a name for you. You'll be marked.` (172)
- `I heard he killed Piet. I don't know if it's true.` (93)

They are short and concrete, they sit in the economy of debt and hunger, and they hedge correctly.

---

## 2. AI / LLM review

### 2.1 Prompt design for a 1.7B model

Confirmed problems:

- **No examples.** The prompt (`Voice.cpp:374-418`) has only rules and the card. Small models copy examples far better than they follow rules. Section 14 says so as next step 1, and it should come before anything else in that list.
- **No addressee.** No slot says who the line is spoken to: Ren, a neighbour, or oneself. The model switches between "you" and "he" within one slot. For example, recognises_ren has `Ren Vale? You're walking towards me...` (11) next to `He let Hale Morik go` (13). Every slot needs `LISTENER: Ren | a neighbour | yourself`.
- **No intent per slot.** The `when` strings (`Voice.cpp:109-116`) describe the scene, not what the line must *do*. Flees should be "panic, a shout, no threats". Bargaining should be "an offer that names `{bribe}`". Ambush should be "a threat to Ren that names your reason". Witness should be "give the place, or say you won't".
- **The whole card goes to Idle.** `SlotUses` returns true for every kind of fact (`Voice.cpp:91`), so Idle gets contract and Ren facts even though its moment says "Ren is not involved" (`Voice.cpp:109`). Result: most idle lines are about Ren, and a mark can mutter about their own contract (section 3.3).
- **Model-specific text in the model-agnostic core.** `/no_think` is hard-coded in `BuildPrompt` (`Voice.cpp:418`). It is redundant with `enable_thinking: false` (`voice_run.py:222`) and belongs in the model profile, not in core code.

### 2.2 The card format: second person is causing role slips

The card states facts in the second person:
- "There is a contract out on you…" (`Voice.cpp:188`)
- "You think you saw…" (`:196`)
- "You heard…" (`:217-219`)

A 1.7B model reads these as speakable text and copies them into the line, keeping the "you". Lines 19, 21, 22, 179 and 210 are this effect. **VOICE.md:355 (next step 2, "facts phrased in the second person throughout") would make it worse.**

Recommendation: write facts the way the character would say them, in the first person, under an explicit speaker header:

```
SPEAKER: Sev Sallow (you are writing as him/her/them, see 4.2)
LISTENER: Ren Vale, the hunter who has you cornered
WHAT SEV KNOWS (Sev's own words):
- "There's a Ledger contract on me. For theft."
- "Word is the hunter killed {victim}."
INTENT: give up, or spit one bitter line. No threats you can't back.
```

A copied fact is then already in the right voice, and "you" means only the listener.

### 2.3 Facts and allowed names per slot: confirmed bugs

I ran `BuildCard` and `CheckLine` against the seed-11 world with a probe linked to `libmorpheus.a`. All of the following are reproduced.

| # | Bug | Where | Effect |
|---|---|---|---|
| a | `believes` is cut to 8 entries but `allowedNames` is not | `Voice.cpp:274` | Names with no fact reach the prompt: "Jun Dunden" for Sev, "Sev Brinsen" for Yara Oster. The model is handed a bare name to make something up about. This is a likely source of `Odile's voice is louder than the wind.` (206) |
| b | A common-knowledge name is hidden if it appears inside a hidden fact | `Voice.cpp:404-407` | "Foundation" disappears from the spots_ren and recognises_ren names for Wren, Yara Oster and Eno, all of whom *live on Foundation*, because it appears in their hidden sighting fact |
| c | `CheckLine` checks against the whole card's names, not the names shown for the slot | `Voice.cpp:515` | `Ren Vale walking past like he owns the street.` passes for spots_ren, even though the prompt hid Ren's name because the persona doesn't know who he is |
| d | An invented proper noun passes at the start of a sentence | `Voice.cpp:549` | `Kessler owes the Ledger more than I do.` passes |
| e | Lower-case invented organisations pass | `Voice.cpp:546` | `The iron saints run this block now.` passes; `soft spot for the quiet hand` (60) passed |
| f | False positive: a capitalised form of address | `Voice.cpp:549` | `Not today, Hunter.` is rejected as `unknown_name` |
| g | Duplicate facts | `Voice.cpp:191-206` | Eno's card has "You think you saw Sev Sallow around Foundation." twice. The duplicate takes one of the 8 places. `doesNotKnow` also has duplicates (Nadia: "Halo Row" twice) |
| h | Two sightings of the same mark in different places are both shown, but only one counts for the check | `Voice.cpp:199-202, 504-511` | Nadia's card says Lio was at both the Docks and the Undertrack. `If he's in the Undertrack, he's got a reason.` is rejected as a contradiction of her own card |

### 2.4 Validator coverage

Every line below was tested with `CheckLine` on real cards.

| Line | Slot | Result | Should be |
|---|---|---|---|
| `Take fifty creds and forget my face.` | bargaining | ok | reject: a number in words, and no `{bribe}` |
| `Three hundred, Ren. That's all I have.` | bargaining | ok | reject (L0: numbers only from `DA_Tuning`) |
| `There's a contract out on me for theft, keep it quiet.` | idle (mark) | ok | the sim's decision (section 3.3) |
| `I don't know where he'd be, but I'll check the docks.` | witness, believes Glasswater | ok | contradiction: "docks" isn't matched, because only the full level name is |
| `Lio Ashsen is hiding up on Halo, I'd bet.` | idle, truth is Halo Row | ok | leak: the check matches the substring "halo row" only (`Voice.cpp:500-501`) |
| `Halo Row prices would kill me.` | idle | leak | ok: a harmless mention of a level |
| `She killed Marek Corow, they say.` | recognises_ren | ok | wrong pronoun for Ren (whatever canon decides) |
| `I've seen him take a lot of grief from the Enforcers down here.` | witness, Foundation | ok | world error |
| `Corvin Ash is dead, I heard.` | idle | ok | reject: a claim about protected cast (VOICE.md 7.5 isn't built) |
| `No idea. Ask someone else.` | witness | ok | only valid if the sim decided this witness refuses |
| `Run! 😱`, `Нет, not me.` | idle | ok | reject: the script check covers lead bytes 0xE3–0xEF only (`Voice.cpp:497-498`) |
| `Saw him near Foundation, I think. Then lower down, near the Undertrack stairs.` | witness | contradiction | correct |

Other confirmed gaps:
- **Required placeholders aren't enforced.** `Voice.cpp:490-495` checks that a placeholder is *allowed*, not that it is *present*. A bargaining line without `{bribe}` passes (sample 24–26).
- **Duplicate and empty candidates are counted.** `ParseLines` keeps duplicates. Rhea's spots_ren reply was the same line twice plus two empties (105–108). Deduplicate before counting the "≥ 2 good" fill.
- **`ParseLines` throws on a bad `\u` escape.** `std::stoul` at `Voice.cpp:448` raises an uncaught `std::invalid_argument` on `"\uZZZZ"`; I reproduced this. In a game backend that is a crash path on model output. Catch it and treat the reply as bad.
- **Multi-sentence lines pass.** The prompt asks for one sentence, but nothing checks it. The word count also merges words joined by an em dash (`look—sharp` counts as 1).
- **The leak check is the wrong tool.** "Doesn't know" is matched as text anywhere in any slot. It misses paraphrases and blocks innocent mentions. For the witness, the structural fix in section 3.1 removes the whole class.

### 2.5 What rules can't catch, and what to do about it

Role slips, invented claims in allowed words, heard-versus-saw, and tone can't be caught by name and digit rules. In order of value for cost:

1. **Take facts out of the model's hands.** Fill-ins for every fact-bearing token (section 3.1). The model writes frames, the sim fills them. This gets rid of contradiction, leak and wrong-place errors for the witness slot outright, and it makes lines reusable across marks.
2. **Few-shot approved barks per slot,** 3–5 of them, written with fill-ins (section 7). This is the biggest single gain for sameness, clichés and voice.
3. **Make the model cite its source.** Change the schema to `{"lines":[{"text":"…","fact":2,"to":"ren"}]}`, with `fact` an enum of the shown fact indexes plus `none`, and `to` an enum of the slot's allowed listeners. Then check that every proper noun in the line appears in the cited fact, or is the speaker or common knowledge. A line citing `none` may contain no proper noun apart from the speaker's own level. This is cheap, deterministic and catches invented faction news.
4. **A claim-pattern blocklist.** Regexes for the patterns the 1.7B reaches for: `'s got a new (boss|leader|client|crew|badge|rule|plan|job|target)`, `I swear`, `like a (knife|blade)`, `not just a .* —`. Also: `I (saw|seen)` when the cited fact is "heard", and `Enforcers` from a persona on levels 1–2.
5. **A judge pass, used at author time (mode A) only.** At dev time, use a larger model to score each line on fidelity to the cited fact, speaker and listener, and slot intent. V4 governs shipping a network model, not dev tooling, so a big local or remote judge at author time is fine if its licence allows. A 1.7B model judging itself at runtime is not worth the budget.
6. **Later: a LoRA trained on the approved pool.** Once mode A has produced a few hundred approved barks, a small adapter on the 1.7B model would lock in the voice far better than prompting. It fits the "swap the model" design: an adapter is just another profile.

### 2.6 JSON schema and sampling

- **Too long is 47 of the 63 rejections.** The schema (`Voice.cpp:420-422`) has no `maxLength` per string. llama.cpp's schema-to-grammar supports `maxLength`. Set it near `maxWords × 7` characters and keep the word check. Without examples, a grammar cap will cut lines off mid-sentence, so also require the line to end in `. ! ? …` and reject it otherwise.
- **Restrict the character set in the grammar.** Use a GBNF string rule over printable ASCII plus `’ — …`, with no digits, and `{` only as the start of a known placeholder. That removes wrong script, digits and emoji at the source.
- **Sampling.** `temperature 0.7, top_p 0.8, top_k 20` matches Qwen3's published non-thinking settings (`voice_run.py:218-220`). For sameness, try `presence_penalty` at 0.5–1.0 (Qwen's guidance allows 0–2) and measure the distinct-line rate.
- **Ask for candidates with different angles.** Instead of "write 4 different lines", give each candidate an angle: "1: use fact A; 2: a plea; 3: a curse; 4: no fact, just mood". This beats sampling tricks for variety.
- **Seed.** Every request uses seed 7 (`voice_run.py:203`). VOICE.md 4.1 wants a seed per request. Derive it from hash(persona, slot, hard fingerprint, attempt). A retry then really changes the seed, and bug reports reproduce per line.

### 2.7 Tokens, latency and whether the budget in VOICE.md holds

I checked these figures against the run's `results3.tsv` and `server.log`.

| Measure | Value |
|---|---|
| Prompt tokens per request | 366 on average (302–459) |
| Prompt tokens actually evaluated | 69 on average: llama.cpp reused the cached prefix |
| Prompt time | 0.67 s on average with the cache. About 3.5 s cold at the measured ~100 tok/s |
| Output | 85 tokens on average, 19.0 tok/s, 4.49 s |
| Real time per request | **~5.2 s** with the cache, ~8 s without |
| Per filled slot (35 of 48 filled) | ~7.1 s |
| Accepted mark (6 slots) | ~31 s of a fully loaded 4-core CPU |

Confirmed problems:

- **Prompt time isn't recorded.** `voice_run.py:235` records `predicted_ms` (generation) only, so the "4.5 s a slot" in VOICE.md:344 leaves out prompt time.
- **The budget formula counts output tokens only.** The big window, "measured tokens/s × window × 0.7" (VOICE.md:227), ignores prompt time. That is about 15 % short with a warm cache and about 45 % short cold. A larger style-guide prefix makes this worse unless it is cached. Budget in **seconds per request**, measured, not in output tokens.
- **The CPU tier while playing is unproven.** The test ran on an idle 4-core CPU with all 4 threads used. In-game, UE5's game thread, Mass crowds and streaming share that CPU. Trickle generation on CPU at tier 1 will probably cost frame time. Until the benchmark scene proves otherwise:
  - limit tier 1 to big windows (lift, rest, contract close, menus);
  - or run it on 1 thread at about a quarter of the speed.
- **Memory.** Q8_0 is 1.8 GB. The KV cache at 4096 tokens is about 0.45 GB (28 layers × 8 KV heads × 128 × 2 × fp16). With UE5 on a 16 GB machine, that is tight. Use Q4_K_M (~1.1 GB) and a 2048-token context for tier 1, and compare quality with Q8 on the same seed.
- **Prefix caching is worth keeping deliberately.** Order the prompt as:
  1. fixed system text and style guide, plus the slot's examples;
  2. the persona header, shared by all of a persona's slots;
  3. the slot's facts and instruction, last.

  Today the slot-filtered "Believes" list comes before the slot-specific tail, so the cache breaks early. Run all of a persona's slots back to back.

### 2.8 Model swap and the eval gate

What's good:
- The profile is data.
- Only `prompt_format` is specific to the model.
- The harness uses the server's own chat template (`--jinja`).
- Lines record which model wrote them.
- Lower-tier lines stay valid after an upgrade.

Gaps:
- Sampling settings are hard-coded for Qwen in `voice_run.py:217-222`, and `/no_think` in core. Both belong in the profile.
- **The gate measures the wrong thing.** "Validator pass rate ≥ 95 %" (VOICE.md:286) is measured by a validator that passed 65 wrong lines out of 125. A model can learn to pass the checks and still be bad. Add:

| Gate metric | How measured | Suggested bar |
|---|---|---|
| Shippable rate | Human or judge-model rating on 30–50 sampled lines per slot type | ≥ 60 % at tier 1, ≥ 80 % at tier 2 |
| Role-slip rate | Judge, plus the `to`/`fact` self-report | ≤ 2 % |
| Lead delivery | Witness lines that contain `{where}` (or the sim's refusal) | 100 % (enforced by the check) |
| Variety | Distinct-line rate across a persona's slots; repeats across personas; share of lines matching a blocklist pattern | Set bars after the first run |
| Real seconds per filled slot | Wall time, prompt plus generation | Fits the tier's window |

- **Golden cards should include adversarial ones:** a mark who is also a friend of the witness, a witness with two conflicting sightings, a persona with 12 facts, a persona who knows protected cast, a witness on the mark's own level.
- **Same harness and seed for the next model.** Qwen3-4B is the obvious next step (same family and template, Apache-2.0). Only `fetch_model.py` and the profile change, which is a good test of the swap design itself.

---

## 3. Game logic review

### 3.1 The witness slot doesn't do its job (blocker)

The GDD's Locate phase (GDD:49) is "question a witness". The witness bark is the only slot that carries gameplay information. In the sample:
- **4 of 26 passing witness lines** state the place the witness believes (lines 127, 128, 145, 160).
- One states a different place and passes: 196, "the docks" from a witness who believes Glasswater.
- The rest say `I don't know where he is` or `Maybe he's trying to get out of Mirethe` (78). The second is invented.
- Yara Oster, whose card says she saw Sev, said `I didn't see him` (77).

Fix:
- **The place and the mark are fill-ins:** `{mark}`, plus `{where}` rendered from a per-level phrase table ("down on Foundation", "in the Undertrack", "out on the Docks"). The check **requires** both.
- **The sim chooses the stance, not the model.** One of:
  - *tells*;
  - *tells, unsure* (fidelity band);
  - *tells, stale* (age band);
  - *won't say* (for example, a friend of the mark: Wren Wickford is Sev's friend and a witness against him);
  - *lies* (if the design wants it).

  Generate frames per stance. The model never decides whether a lead is given.
- **Use the same lead as the UI.** The card picks the last sighting of an accepted mark (`Voice.cpp:199-202`). `Simulation::Leads` ranks by fidelity and age. Build the witness card from that witness's top `Lead`, so the bark and the map's search zone can't disagree. Hedging should come from the same fidelity and age bands the UI uses. Today, a sighting 208 shifts old (Eno, Mara) is stated as firmly as a fresh one, and the hedge threshold of 0.5 (`Voice.cpp:197`) is unrelated to `Lead`.
- **Optional, and good for pillar 1:** let the witness mention one description fragment the sim says they noticed (`{detail}`, drawn from the bounty's fragments). That turns a bark into a real clue for the Identify phase.

### 3.2 The slot set against what the player meets

| Slot | Trigger (`SlotsFor`, `Voice.cpp:287-309`) | Problem |
|---|---|---|
| Idle | everyone | Fed every fact, including Ren and contract facts. It should get level, mood, hoarding, ties and memories that aren't about Ren |
| SpotsRen | everyone | The 12-word cap in the spec and 4 candidates are fine. Most crowd members only need this and Idle |
| RecognisesRen | `rumoursHeard > 0` | Hearing a rumour isn't knowing Ren's face. Recognition should be a sim fact (has seen Ren, or Ren's notoriety on this level) |
| Flees / Cornered / Bargaining | open bounty | No "gives up" or "captured" slot for the walk to Deliver (GDD:52–53), which is where a mark talks most |
| Ambush | sworn | Needs the reason as a fill-in (`{victim}`), from the memory that caused the oath. Lines 41–44 show the model can't connect them |
| Witness | any sighting of an active mark | Includes **posted** marks (see 3.4) |
| *(missing)* Grudge | grudge without an oath | Sev and Eno "hold a grudge" but have nothing to say beyond RecognisesRen. VOICE.md 3 lists Grudge as a conversation, but a bark is cheap |
| *(missing)* Requester | the persona posted the contract | Yara Oster posted Sev's contract (requester = 8) and is also a witness. Her card never says so, which loses the best line in the scene |
| *(missing)* Released | `WasReleasedByRen` memory | The "you let me go" payoff for the bribe choice; it costs Ledger Standing in the GDD |

Keep v1 small: Idle, SpotsRen, Flees, Cornered, Bargaining, Witness and Ambush. Then add Requester and Released, which are cheap and pay off player choices.

### 3.3 Marks giving themselves away (pillar 1)

The mark's Idle and SpotsRen prompts carry "There is a contract out on you" (`Voice.cpp:188`, `92`). A mark muttering about their contract within earshot is a verbal tell before the GDD's scan or bolt tell (GDD Fairness rules). Decoys don't get the equivalent nervous lines, so the tell is unique to the true mark. This is the sim's and the designer's call, not the model's:
- either strip contract facts from a mark's ambient slots;
- or give decoys matching "nervous" barks, so an overheard line narrows the field without solving it.

### 3.4 Priority and queue: where the code differs from VOICE.md 6.3

| VOICE.md | Code (`Voice.cpp:311-333`) | Consequence (seed 11, day 60) |
|---|---|---|
| Witness of an **accepted** contract: 70 | Any sighting of an accepted **or posted** mark: 70 | 5 of the 12 voiced personas are witnesses for Lio Ashsen's *posted* contract. The next day, every sighting fact about Lio was gone from the 40 top cards (my probe). The budget was spent on a contract Ren never took |
| — | Posted mark: 65, below its own witnesses | The mark Ren is most likely to take next ranks below people who saw them |
| Ties: not specified | Broken by persona id | Better leads on Sev's accepted contract (Fen Brinik, fidelity 0.90; Brask; Sela Quill) were skipped in favour of lower ids |
| Sworn avenger "on Ren's level or the next" | Any sworn avenger | Not a problem yet with 2 levels |
| "Personas on the level Ren is heading to": 50 | Not built | — |
| Recurring named cast: 40 | `protectedCanon` → 40 | Protected cast get generated (section 4.3) |

Rank witnesses by `Leads()` score, and only for accepted contracts. Give the top 1–2 posted marks that Ren can see on the board 65–75, so their lines are ready when he accepts. Accepting a contract is the moment that matters, and 31 s of CPU for the mark's slots is too slow to start only then.

### 3.5 Fingerprints: right idea, wrong granularity

- **One fingerprint per persona, not per slot.** The hard hash covers every belief (`Voice.cpp:276-279`). A new hoarding rumour therefore invalidates the mark's Cornered lines. VOICE.md 8 keys the cache by persona + slot + hard fingerprint, so hash **only the facts that slot uses**. In my 10-day probe, per-slot hashing would have kept 96 of 266 invalidated slots (36 %).
- **Invalidation is constant.** Over 40 top personas and 10 quiet days (Ren idle), the hard fingerprint changed 98 times. That is roughly a quarter of personas every day. Part of this is order churn: the top-2 ties are chosen by affinity (`Voice.cpp:263-273`), so drifting affinity swaps "X is your friend" for "Y is your workmate". Hash a sorted set, and only the slot's facts.
- **The soft fingerprint never changed in those 10 days.** Mood thresholds rarely flip, and temperament is fixed at birth, so it doesn't belong in the soft hash. Nearly every sample card says "Mood: getting by". The soft path is effectively dead, and tone differentiation is weak. Feed mood from more signals the sim already has: debt and missed payments, a recent memory's valence, level unrest, recent Ren events on the level.
- **Mismatches with VOICE.md 6.2.** Unrest is meant to be soft but enters the hard hash through a Level belief (`Voice.cpp:260`). `bribe` is in the hard hash (`:278`) although it is a display-time fill-in, so changing the amount needlessly invalidates lines.
- **Recheck cached lines when picking.** `CheckLine` is cheap. Run it again in the runtime picker against the *current* card. A line that was valid when written but now names a level that has become the truth (the mark moved) gets dropped. This keeps VOICE.md's promise that a cached line never says something false.

### 3.6 Can a cached line become false or contradict gameplay?

Yes, in these ways. Each has a fix.

| Case | Fix |
|---|---|
| The mark has no pronoun in the sim (`Persona` has no such field; `World.h:121-159`), so the model guesses. Wren is "she" in one line; marks are always "he". The MetaHuman on screen may differ | Add a pronoun field to `Persona` (MetaHuman selection needs it anyway). Until then, generated lines use names, never third-person pronouns, for marks and Ren |
| Witness hedging disagrees with the lead UI's sureness | Choose the stance and hedge from `Lead` (3.1) |
| A Cornered or Bargaining line repeats after Ren refused the bribe | A picker rule: one Bargaining line per encounter, then Cornered |
| An invented relative ("my sister") contradicts a later sim fact | Named ties as fill-ins; the `fact` citation (2.5) |
| A line naming a person who has since died or been captured | Already handled for ties (`AtLarge`, `Voice.cpp:266`), but not for people in Ren rumours. Add life state to those facts ("Ulla Veyden, dead") |

### 3.7 Determinism and failure modes

- **Determinism holds.** The sim never reads lines, and `Voice_NeverChangesTheWorld` checks it. One rule to write down before the Unreal picker is built: **the picker must never use `World::rng`**. Choosing between variants with the sim's RNG would fork saves depending on which model is installed.
- **All slots falling back.** With TemplateBackend not built yet, the 21 % of slots that "fall back to the template" currently fall back to nothing. Build templates before the backend. That is VOICE.md build step 4, and it is the minimum-spec game (V3).
- **Stale cache after loading an older save.** The cache is keyed by fingerprint, so this is safe as long as the picker rechecks (3.5).
- **A crash in the model process.** The child-process design (VOICE.md 4.3) is right. `ParseLines` must not throw (2.4).

---

## 4. L0 and canon

### 4.1 L0 "Isaac approves every line of dialogue" (L0.md:22)

VOICE.md says B is decided but needs that L0 line reworded (VOICE.md:328). L0.md still says every line. Until Isaac rewords it, shipping B breaks L0. This is a Needs row, not a code issue. Mode A meets L0 as written.

### 4.2 Ren's pronouns: canon conflict

The system prompt tells the model "Ren Vale is a bounty hunter (he/him)" (`Voice.cpp:376`), and the sample is full of "he" for Ren. L0.md:4 and the GDD (GDD:158, 160) refer to Ren as **they/them**: "their father", "hunts their way", "gives them a visor". The Ambush spec also says "make them pay" (`Voice.cpp:115`). One source is wrong, and by L0 an agent must not silently pick one. **Raise it as a Needs row for Isaac.** Meanwhile, write approved barks that address Ren as "you", "Vale" or "hunter" and avoid third-person pronouns, so the pool survives either answer. Add a pronoun check to the validator once canon is settled.

### 4.3 Protected cast

`Leads()` for Sev's contract includes **Brask** (story contract 1's mark) and **Sela Quill** (GDD cast). Corvin Ash appears in other cards' facts, and the model invented claims about him: `Corvin's got a new suit` (85), `I heard he's got a new crew` (76). PLAN.md says the authored spine "Morpheus never touches". VOICE.md 7.5's cast rule isn't built. Recommendations:
- **Never generate for protected cast.** Authored lines only.
- **A protected name may appear only through a cited fact,** checked by 2.5 item 3.

### 4.4 Numbers

"Numbers live in DA_Tuning only, never in … player-facing text" (L0). The digit check is in place, but numbers written as words pass (2.4). Add a number-word list: one to twenty, tens, hundred, thousand, dozen, half, and "creds"/"credits" next to them.

### 4.5 World consistency

- No Enforcers below the Docks (GDD:146, PLAN.md:44).
- The Ledger is an organisation, not a place.
- The currency is ₡, which appears only through `{bribe}`.

All three are breached in the sample. Make them part of the style guide and the claim blocklist.

---

## 5. Story and character voice

### 5.1 Judged against Mirethe

Mirethe's voice, from the GDD: debt, scarcity, water, a city that owns you; a lawless bottom and polite, cold towers; Ren is "quiet, precise, angry". A grounded register with no genre theatre. The best sample lines hit this (`another meal without a bribe`, `the ledger says I owe them a fortune`). Most don't, because:

- **Generic thriller vocabulary** stands in for world texture: knives, blades, ghosts, predators, smirks.
- **Nobody sounds like their job or their level.** A 46-year-old Cartel grower and a 19-year-old chemist talk the same way. The card gives job and temperament as labels with no guidance on how they change speech.
- **Temperament lists contradict themselves and mean little to the model:** "greedy, fickle, kind, short-tempered". Map each trait to one concrete speech habit (5.2).
- **The mood is almost always "getting by"** (3.5), so there is no emotional colour.
- **The moments are too thin for a writer, let alone a 1.7B model.** "A hunter you do not know by name walks past you" gives no intent, no listener and no stakes. A human writer handed only this card would ask: who am I talking to, and what do I want? The card should answer both.

### 5.2 Proposed style guide outline (`Voice/style_mirethe.txt`, for Isaac to approve)

1. **The world in three lines.** Everyone owes the Ledger. Water and food run short at the bottom. Hunters are the Ledger's dogs, feared more than respected.
2. **Register by level.**
   - *Foundation:* blunt, profane, Cartel and Hand are the law.
   - *Undertrack:* few words, quiet, wary.
   - *Docks:* union and crew talk, shifts and cargo; Enforcers present.
   - *Halo Row:* fast, gossipy, hustling.
   - *Glasswater:* polite, cold, threats said softly.
3. **Line rules.**
   - One sentence, two at most. Contractions. Present tense.
   - Concrete nouns from the world: water, rations, the board, marker, shift, lift, purifier.
   - No similes. No narration. No stage directions.
4. **Facts.**
   - At most one fact per line.
   - Say "heard" when the fact is heard.
   - Hedge words by band: *sure* (no hedge), *unsure* ("I think", "might've been"), *stale* ("days back").
   - Never add news about people or organisations.
5. **Speaker.** You are the character, never Ren. "You" in a line is always the listener the slot names.
6. **Traits as speech habits.**
   - *timid:* short and trailing off;
   - *bold:* orders;
   - *greedy:* talks price;
   - *kind:* worries about someone named;
   - *cold:* clipped;
   - *talkative:* adds a second clause;
   - *short-tempered:* swears.
7. **Job vocabulary** (a few words each, for Isaac to approve):
   - grower: vats, yield;
   - medic: patch, dose;
   - chemist: batch, cook;
   - labourer: shift, haul;
   - water tech: filters, pressure.
8. **Banned.**
   - "I swear", "'s got a new", "like a knife/blade", "ghost", "predator", "smirk".
   - Coffee and other Earth-isms (Isaac to rule).
   - Enforcers on levels 1–2.
   - The Ledger as a place.
   - Numbers in any form.
   - Third-person pronouns for Ren or for marks until canon and the sim provide them.
9. **Profanity level.** For Isaac (rating decision). The sample already uses "bastard" and "shit".
10. **Per-slot cards.** Listener, intent, fill-ins it must use, length, and 3–5 approved examples (section 7).

---

## 6. Ranked findings

### Blockers (block shipping B; testing can go on)

| # | Finding | Evidence |
|---|---|---|
| B1 | The witness slot rarely delivers the lead, and the sim doesn't choose the witness's stance | 4 of 26 passing witness lines state the believed place; 196 states the wrong one and passes; 3.1 |
| B2 | Second-person facts cause role slips, and VOICE.md next step 2 points the wrong way | Lines 19, 21, 22, 179, 210; `Voice.cpp:188,196,217` |
| B3 | Canon conflicts must go to Isaac: Ren's pronouns (prompt vs L0 and GDD); the L0 approval line for B; protected cast are generated | `Voice.cpp:376`, L0.md:4 and :22, GDD:158; `Leads()` includes Brask and Sela Quill |
| B4 | The pass rate isn't a quality measure; about half the passing lines are wrong | 1.1; VOICE.md:286 gate |

### Important

| # | Finding | Where |
|---|---|---|
| I1 | Name pipeline bugs: orphan names after truncation, own level hidden, check uses all names, invented names at sentence start, lower-case invented organisations, "Hunter" false positive | `Voice.cpp:274, 404-407, 515, 546-549` |
| I2 | Numbers in words pass; required `{bribe}` not enforced | `Voice.cpp:487-495` |
| I3 | Leak and contradiction checks are text-based, witness-only and full-name-only | `Voice.cpp:500-511` |
| I4 | Fingerprints per persona, not per slot; tie-order churn; dead soft path; unrest and bribe in the hard hash | `Voice.cpp:263-283` |
| I5 | Priority differs from VOICE.md 6.3: posted-contract witnesses at 70 outrank the posted mark at 65; ties broken by id; protected cast at 40 | `Voice.cpp:317-326` |
| I6 | Idle fed every fact; no listener or intent per slot; mark's ambient barks are a pillar-1 tell; requester not on the card; "someone close to you" invites invented relatives | `Voice.cpp:91, 109-116, 188, 244-245` |
| I7 | Latency excludes prompt time; budget counted in output tokens; CPU tier during play unmeasured; RAM tight at Q8 | `voice_run.py:235`, VOICE.md:227, :344 |
| I8 | No length or charset limit in the schema (too_long is 75 % of rejections); duplicates and empties counted; `ParseLines` can throw | `Voice.cpp:420-422, 448`; `morpheus_voice.cpp:139-148` |
| I9 | No pronoun or gender in `Persona`, so the model guesses for every NPC | `World.h:121-159` |

### Nice to have

| # | Suggestion |
|---|---|
| N1 | Order the prompt for prefix caching; run each persona's slots back to back |
| N2 | `fact`/`to` self-citation in the schema, plus a claim-pattern blocklist |
| N3 | Per-candidate angles; try `presence_penalty`; per-request seeds |
| N4 | Move Qwen specifics (`/no_think`, sampling) into the profile |
| N5 | Eval gate: shippable rate, role-slip rate, lead delivery, variety, seconds per filled slot; adversarial golden cards |
| N6 | Recheck cached lines when picking; picker RNG separate from `World::rng` |
| N7 | Slots: Requester, Released, Gives up/Captured, Grudge |
| N8 | LoRA on the approved pool once mode A has a few hundred lines; use a big model as generator and judge at author time |
| N9 | Tests to add: orphan names; own level always allowed; spots_ren rejects "Ren"; number words; bargaining requires `{bribe}`; witness requires `{where}`; no generation for `protectedCanon`; per-slot fingerprint stability; `ParseLines` doesn't throw on bad escapes |

---

## 7. Example approved barks (candidates for few-shot, for Isaac to approve)

These are written to the style guide above. Fill-ins are rendered by the sim:
- `{mark}`, `{victim}`: names;
- `{where}`: a level phrase such as "down on Foundation";
- `{bribe}`: an amount from `DA_Tuning` at display time;
- `{offence}`: from the bounty.

Ren is addressed as "you", "Vale" or "hunter", and never by a third-person pronoun, until canon settles 4.2. Each example shows the fact it uses, so the model learns to cite.

| Slot | Listener | Fact used | Line |
|---|---|---|---|
| Idle | self | level water shortage | Purifier's down again. Boil it twice and hope. |
| Idle | neighbour | debt (mood) | Ledger wants its marker Friday. I want a Friday off. |
| Idle | self | none | Shift's done and I'm still hungry. Same as yesterday. |
| SpotsRen | self | none | Ledger's dog on the stairs. Eyes down. |
| SpotsRen | neighbour | none | Hunter. Somebody's night just got worse. |
| SpotsRen | self (is a mark) | contract | Don't run. Running's what they look for. |
| RecognisesRen | Ren | heard Ren killed {victim} | Vale. I heard what happened to {victim}. |
| RecognisesRen | self | heard Ren took a bribe | That's Vale. The one with a price. |
| RecognisesRen | Ren (afraid) | none | I'm nobody, Vale. Keep walking. |
| Flees | anyone | none | Not today, hunter! |
| Flees | crowd | none | Move! Out of my way! |
| Flees | Ren | contract | The Ledger can have my bones first! |
| Cornered | Ren | contract for {offence} | All right. All right. You've got me. |
| Cornered | Ren | contract for {offence} | We were starving. Write that on your little form. |
| Cornered | Ren | none | Whatever they pay you, it's not enough to be their dog. |
| Bargaining | Ren | bribe | {bribe}. All I've got. Tell them I got away. |
| Bargaining | Ren | bribe | Take {bribe} and lose my face. The Ledger never needs to know. |
| Bargaining | Ren | bribe | {bribe}, hunter. Your debt won't ask where it came from. |
| Ambush | Ren | Ren killed {victim} (close tie) | This is for {victim}, Vale. |
| Ambush | Ren | same | You don't remember {victim}. I do. |
| Ambush | Ren | Ren took {victim} for the board | You sold {victim} for a fee. I'm doing you for free. |
| Witness (tells) | Ren | Lead, sure | {mark}? {where}. Saw them myself. |
| Witness (unsure) | Ren | Lead, low fidelity | Might've been {mark}, {where}. Light was bad. |
| Witness (stale) | Ren | Lead, old | {mark} was {where}, but that was days back. |
| Witness (won't say) | Ren | sim: friend of the mark | {mark}'s a friend. Find someone else to ask. |
| Requester (new) | Ren | posted the contract | You got {mark}? Then I can sleep. |
| Released (new) | Ren | `WasReleasedByRen` | You let me walk once, Vale. I haven't forgotten. |

The witness frames use "them" for the mark only because the sim has no pronoun field yet (I9). Once it does, `{mark_they}`-style fill-ins can replace it.

---

## 8. Top 8 changes, in priority order

1. **Make fact-bearing slots driven by fill-ins, with stances chosen by the sim.** The witness gets `{mark}` and `{where}` from that witness's top `Lead`. The stance is one of tells / unsure / stale / won't say, chosen by the sim. Bargaining requires `{bribe}`, and Ambush gets `{victim}`. The check requires these fill-ins. This fixes B1, most of I3, and the lead–UI consistency problem.
2. **Rewrite the card and prompt as speaker, listener, intent and facts in the speaker's own words.** Drop the second-person facts and "someone close to you" (use named ties). Give every slot its own facts, so Idle is no longer fed contract and Ren facts. Revise VOICE.md next step 2 to match. This fixes B2 and I6.
3. **Write the style guide and 3–5 approved few-shot barks per slot (section 7), and get Isaac's sign-off.** Put them in a cached prompt prefix.
4. **Raise three Needs rows for Isaac:**
   - Ren's pronouns (prompt vs L0 and GDD);
   - rewording L0 for mode B;
   - protected cast are never generated (author-only).

   Add a pronoun field to `Persona` for NPCs.
5. **Fix the validator and parser bugs:**
   - orphan names after truncation;
   - own level hidden;
   - check against the slot's shown names;
   - invented names at the start of a sentence;
   - numbers written as words;
   - required placeholders;
   - partial level names;
   - deduplicate and drop empties;
   - `ParseLines` must not throw.

   Add the tests listed in N9.
6. **Constrain output harder:**
   - `maxLength` and a character-class grammar in the schema;
   - require terminal punctuation;
   - `fact`/`to` self-citation;
   - a claim-pattern blocklist (Enforcers on levels 1–2, "'s got a new", clichés).
7. **Fix the cache and queue logic:**
   - per-slot hard fingerprints over sorted fact sets;
   - give the soft fingerprint real inputs, or remove it;
   - recheck lines when picking;
   - priority per VOICE.md 6.3: accepted-contract witnesses only, ranked by `Leads()`; visible posted marks above their witnesses; no protected cast.
8. **Fix measurement and the gate, then rerun.**
   - Record prompt plus generation wall time, and budget in seconds.
   - Benchmark the CPU tier with UE running.
   - Add shippable rate, role-slip rate, lead delivery and variety to the gate.
   - Rerun Qwen3-1.7B (Q8 and Q4_K_M) and Qwen3-4B on seed 11 with the same harness, so the gain from changes 1–6 is measured separately from the gain from model size.
