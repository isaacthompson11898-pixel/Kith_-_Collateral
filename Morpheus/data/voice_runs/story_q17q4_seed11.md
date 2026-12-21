
## Contract 98 (accepted): a story about whether the law is fair to the poor

There is a Ledger contract on Sev Sallow for theft, on Foundation. Theme: justice.

### Node 0 (entry): hook, requester Yara Oster (she/her, chemist), asks
Intent: Ask the hunter to take the contract on Sev Sallow. Your reason is in FACTS; add nothing to it.

- "Sev Sallow knew the law was broken, but the Ledger didn’t care. Bring them in, hunter."
- "I can’t trust the board, but they’ll pay for what Sev Sallow did. Find them before they’re gone."
  -> [accept] Take the contract (node 1)
  -> [decline] Not my problem (ends)

### Node 1: search, witness Yara Oster (she/her, chemist), stale
Intent: Tell the hunter Sev Sallow was on Foundation, but that was days ago.

- "Foundation was the last place Sev Sallow appeared?"
- "Days ago, Foundation was the heart of the theft mystery."
  -> [track] Head to Foundation (node 5)
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Oro Torholm (he/him, labourer), trade
Intent: Say you'll tell the hunter where Sev Sallow went if he brings your level some medicine. Don't give the place yet.

- "I know where Sev Sallow went. Bring me medicine and I'll tell you where Sev Sallow went."
- "Fix that and I'll talk. Medicine costs too much down here."
  -> [fetch] Bring medicine (node 3)
  -> [question] Ask someone else (node 4)

### Node 3: search, witness Oro Torholm (he/him, labourer), tells
Intent: The hunter brought the medicine. Keep your word: tell him Sev Sallow went to Foundation.

- "Foundation, mark. You brought the medicine, so here it is."
  -> [track] Head to Foundation (node 5)

### Node 4: search, witness Wren Wickford (she/her, labourer), refuses
Intent: Refuse to tell the hunter anything about Sev Sallow. Make it clear why: Sev Sallow is one of yours.

- "Sev Sallow knows what they're doing, and I won't let them hurt them."
- "I don't sell out my own. Sev Sallow is one of mine."
  -> [question] Ask someone else (node 5)

### Node 5: confront, mark Sev Sallow (she/her, grower), runs
Intent: Panic and run: a shout, no threats, no explanations.

- "I've got a shift to shift."
- "The board's got a marker on me."
  -> [track] Give chase (node 6)

### Node 6: confront, mark Sev Sallow (she/her, grower), defiant
Intent: Stand your ground and spit one bitter line at the hunter. No threats you can't back.

- "You've got me, but I don't owe them anything."
- "I didn't have a choice, but I won't be their dog."
  -> [capture] Bring them in alive (node 8)
  -> [kill] Kill them (node 13)
  -> [question] Hear them out (node 7)

### Node 7: confront, mark Sev Sallow (she/her, grower), offers
Intent: Offer the hunter ₡213 to let you go. Make it sound like everything you have.

- "₡213 is the only thing I can offer. Tell them I got away."
- "Your debt won't ask where it came from. ₡213 is the only way out."
  -> [take_bribe] Take the money (node 9)
  -> [refuse] No deal (node 6)

### Node 8: resolution, mark Sev Sallow (she/her, grower), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "The Ledger has me. It's over."
- "I'm not their prisoner anymore. I'm their scapegoat."
  -> [leave] Hand them to the Ledger (node 14)

### Node 9: resolution, mark Sev Sallow (she/her, grower), relieved
Intent: The hunter took your money and let you go. Thank him or warn him as you slip away.

- "I paid and I'm free. You never saw me."
- "The ledger's board took my rations. I'm free, but I'm gone."
  -> [leave] Let them go (node 12)

### Node 10: aftermath, requester Yara Oster (she/her, chemist), satisfied
Intent: React to Sev Sallow being brought in alive: relief or grim satisfaction.

- (template: no generated line passed)
  -> [leave] Leave (ends)

### Node 11: aftermath, requester Yara Oster (she/her, chemist), cold
Intent: Sev Sallow is dead. Show cold approval.

- "I won’t let them find me here."
- "The Ledger’s board is watching. They’ll come for me next."
  -> [leave] Leave (ends)

### Node 12: aftermath, requester Yara Oster (she/her, chemist), furious
Intent: You found out the hunter let Sev Sallow walk for money. Be angry.

- (template: no generated line passed)
  -> [leave] Leave (ends)

### Node 13: aftermath, kin Wren Wickford (she/her, labourer), vengeful
Intent: The hunter killed Sev Sallow. Make him feel it, and say what Sev Sallow was to you.

- "You gave Sev Sallow a chance. I took it for myself."
  -> [leave] Walk on (node 11)

### Node 14: aftermath, kin Wren Wickford (she/her, labourer), grieving
Intent: The hunter took Sev Sallow to the Ledger. Curse him or beg for Sev Sallow.

- "Sev Sallow is my friend, but the Ledger is watching. I can't let them touch her."
- "The price of a shift is too high, but I'll risk everything to protect Sev Sallow."
  -> [leave] Walk on (node 10)


## Crowd barks

**Vos Ostholm** (he/him, water tech, The Undertrack; shaken by something recent)

- bark.idle: (template)
- bark.spots_ren: "The board's shifting, but I'll stay put."
- bark.spots_ren: "Water's low, but I'll keep the rations."
- bark.recognises_ren: "The board’s eyes are on us now."
- bark.recognises_ren: "I’m nobody, Wren Ivelton. Keep walking."
**Lio Pryvale** (he/him, grower, The Undertrack; getting by)

- bark.idle: (template)
- bark.spots_ren: "The board's eyes are on me, but I'll keep moving."
- bark.spots_ren: "Shifts are tight, but I'll make it through."
- bark.recognises_ren: "I saw him coming, but not sure if he’s still alive."
- bark.recognises_ren: "He’s got the Wren Ivelton in his sights—no mercy, no mercy."
**Fen Lomer** (he/him, labourer, The Undertrack; behind on Ledger payments)

- bark.idle: (template)
- bark.spots_ren: "Marker on the board. Time to shift."
- bark.recognises_ren: "You think you're the only one who owes the Ledger?"
- bark.recognises_ren: "I'm nobody, Wren Ivelton. Keep walking."
**Nadia Narvale** (she/her, hunter, Foundation; getting by)

- bark.idle: (template)
- bark.spots_ren: "Keep moving, don’t look. The board’s shifting again."
- bark.spots_ren: "Marker on the wall—no one’s watching. Just keep walking."
- bark.recognises_ren: "Keep away, Ren. No need for trouble."
- bark.recognises_ren: "The board says to move. Don't let him near us."
**Dara Dunwell** (she/her, labourer, The Undertrack; getting by)

- bark.idle: (template)
- bark.spots_ren: (template)
- bark.recognises_ren: "Vale? I heard he let Emre Eskric go for a bribe."
- bark.recognises_ren: "The board wants him out. They’ll pay if he stays."
**Zed Ivelby** (he/him, labourer, The Undertrack; getting by)

- bark.idle: (template)
- bark.spots_ren: "Marker on the board. Price rises."
- bark.spots_ren: "Shifts are tight. Rations are thin."
- bark.recognises_ren: "The board’s eyes are on us, but we’re still moving."
- bark.recognises_ren: "No one’s watching but the ledger—stay low."
