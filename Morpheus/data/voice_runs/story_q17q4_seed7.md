
## Contract 113 (accepted): a story about whether the law is fair to the poor

There is a Ledger contract on Quin Eskric for theft, on The Undertrack. Theme: justice.

### Node 0 (entry): hook, requester Teza Tormar (he/him, hunter), asks
Intent: Ask the hunter to take the contract on Quin Eskric. Your reason is in FACTS; add nothing to it.

- "Quin Eskric knows the price of breaking the law. Bring them in, hunter."
  -> [accept] Take the contract (node 1)
  -> [decline] Not my problem (ends)

### Node 1: search, witness Yara Wickric (she/her, labourer), refuses
Intent: Refuse to tell the hunter anything about Quin Eskric. Make it clear why: Quin Eskric is one of yours.

- "Quin Eskric knows what we’re hiding. Don’t let them find out."
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Volk Corvale (she/her, clerk), trade
Intent: Say you'll tell the hunter where Quin Eskric went if he brings your level some medicine. Don't give the place yet.

- "I know where Quin Eskric went. Bring me medicine and I'll tell you where Quin Eskric went."
- "Fix that and I'll talk. Medicine costs too much down here."
  -> [fetch] Bring medicine (node 3)
  -> [question] Ask someone else (node 4)

### Node 3: search, witness Volk Corvale (she/her, clerk), tells
Intent: The hunter brought the medicine. Keep your word: tell him Quin Eskric went to the Undertrack.

- "The Undertrack, clerk. I saw Quin Eskric there."
- "The Undertrack, board. You brought the medicine, so here it is."
  -> [track] Head to the Undertrack (node 5)

### Node 4: search, witness Bex Torton (he/him, clerk), stale
Intent: Tell the hunter Quin Eskric was on Foundation, but that was days ago.

- "Foundation was the last place Quin Eskric appeared?"
- "Days ago, Foundation was the scene of a theft."
  -> [track] Head to Foundation (node 5)
  -> [question] Ask someone else (node 5)

### Node 5: confront, mark Quin Eskric (they/them, labourer), runs
Intent: Panic and run: a shout, no threats, no explanations.

- "Not today, crowd!"
  -> [track] Give chase (node 6)

### Node 6: confront, mark Quin Eskric (they/them, labourer), begs
Intent: Beg the hunter to let you go, and say why it matters.

- "You've got me, but I'm not their dog."
- "I didn't have a choice, but I'm not their slave."
  -> [capture] Bring them in alive (node 8)
  -> [kill] Kill them (node 13)
  -> [question] Hear them out (node 7)

### Node 7: confront, mark Quin Eskric (they/them, labourer), offers
Intent: Offer the hunter ₡456 to let you go. Make it sound like everything you have.

- "₡456 is the only way out. Tell them I got away."
- "I can pay ₡456. The Ledger never needs to know."
  -> [take_bribe] Take the money (node 9)
  -> [refuse] No deal (node 6)

### Node 8: resolution, mark Quin Eskric (they/them, labourer), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "The price of a shift is higher than ever."
- "I've paid the Ledger enough to know it's over."
  -> [leave] Hand them to the Ledger (node 14)

### Node 9: resolution, mark Quin Eskric (they/them, labourer), relieved
Intent: The hunter took your money and let you go. Thank him or warn him as you slip away.

- "I paid and I'm free. You never saw me."
- "The price was high, but I paid. You never saw me."
  -> [leave] Let them go (node 12)

### Node 10: aftermath, requester Teza Tormar (he/him, hunter), satisfied
Intent: React to Quin Eskric being brought in alive: relief or grim satisfaction.

- "You took the risk. Good work."
  -> [leave] Leave (ends)

### Node 11: aftermath, requester Teza Tormar (he/him, hunter), cold
Intent: Quin Eskric is dead. Show cold approval.

- "I marked Quin Eskric for death. No more talk."
- "The Ledger pays well. They’ll come for Quin Eskric soon."
  -> [leave] Leave (ends)

### Node 12: aftermath, requester Teza Tormar (he/him, hunter), furious
Intent: You found out the hunter let Quin Eskric walk for money. Be angry.

- "You knew about the theft?"
- "You took the risk?"
  -> [leave] Leave (ends)

### Node 13: aftermath, kin Zed Dunwell (she/her, labourer), vengeful
Intent: The hunter killed Quin Eskric. Make him feel it, and say what Quin Eskric was to you.

- "You're the one who took Quin Eskric from the board. I'm the one who'll pay."
  -> [leave] Walk on (node 11)

### Node 14: aftermath, kin Zed Dunwell (she/her, labourer), grieving
Intent: The hunter took Quin Eskric to the Ledger. Curse him or beg for Quin Eskric.

- "Quin Eskric is family, but the Ledger won't let us keep her. You should take her instead."
  -> [leave] Walk on (node 10)


## Contract 115 (posted): a story about whether the law is fair to the poor

There is a Ledger contract on Ari Karric for theft, on The Undertrack. Theme: justice.

### Node 0 (entry): hook, requester Ivo Brinby (he/him, labourer), asks
Intent: Ask the hunter to take the contract on Ari Karric. Your reason is in FACTS; add nothing to it.

- "Ari Karric knew the Ledger's rules, but they didn't know how far they'd go. Bring them in, hunter."
- "I put the contract on Ari Karric for theft. Find them before they're gone."
  -> [accept] Take the contract (node 1)
  -> [decline] Not my problem (ends)

### Node 1: search, witness Yara Wickric (she/her, labourer), stale
Intent: Tell the hunter Ari Karric was on the Undertrack, but that was days ago.

- "The Undertrack was the last place Ari Karric appeared?"
- "Days ago, the Undertrack was the heart of the chase."
  -> [track] Head to the Undertrack (node 4)
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Hale Morow (he/him, water tech), refuses
Intent: Refuse to tell the hunter anything about Ari Karric. Make it clear why: Ari Karric is one of yours.

- "Ari Karric knows more than they let on. Don't let them hurt you."
- "The board wants what's theirs. Don't let them take Ari Karric from you."
  -> [question] Ask someone else (node 3)

### Node 3: search, witness Ivo Brinby (he/him, labourer), stale
Intent: Tell the hunter Ari Karric was on the Undertrack, but that was days ago.

- "The Undertrack was the last place Ari Karric appeared?"
- "Days ago, the Undertrack was the scene of a theft."
  -> [track] Head to the Undertrack (node 4)
  -> [question] Ask someone else (node 4)

### Node 4: confront, mark Ari Karric (she/her, water tech), runs
Intent: Panic and run: a shout, no threats, no explanations.

- "I'm getting by, but the board is watching."
- "The price is high, but I'll pay."
  -> [track] Give chase (node 5)

### Node 5: confront, mark Ari Karric (she/her, water tech), bitter
Intent: Give up with one bitter line about why you did it.

- "You've got to be kidding me..."
- "I didn't have a choice, but I did it anyway."
  -> [capture] Bring them in alive (node 7)
  -> [kill] Kill them (node 12)
  -> [question] Hear them out (node 6)

### Node 6: confront, mark Ari Karric (she/her, water tech), offers
Intent: Offer the hunter ₡456 to let you go. Make it sound like everything you have.

- "₡456 is the price I can pay. The Ledger never needs to know."
- "Your debt won't ask where it came from. ₡456 is the price I can pay."
  -> [take_bribe] Take the money (node 8)
  -> [refuse] No deal (node 5)

### Node 7: resolution, mark Ari Karric (she/her, water tech), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "The Ledger has me. I'm done."
- "I'm not running. I'm staying."
  -> [leave] Hand them to the Ledger (node 13)

### Node 8: resolution, mark Ari Karric (she/her, water tech), relieved
Intent: The hunter took your money and let you go. Thank him or warn him as you slip away.

- "I paid and I'm free. You never saw me."
- "The price is high, but I'm clear. You'll never find me here."
  -> [leave] Let them go (node 11)

### Node 9: aftermath, requester Ivo Brinby (he/him, labourer), satisfied
Intent: React to Ari Karric being brought in alive: relief or grim satisfaction.

- "You’re lucky you’re alive, Ren. The board’s watching."
- "I’ll take care of it. Don’t let them touch you."
  -> [leave] Leave (ends)

### Node 10: aftermath, requester Ivo Brinby (he/him, labourer), cold
Intent: Ari Karric is dead. Show cold approval.

- "They’ll pay for what they did."
- "I’ve seen enough. No more shifts."
  -> [leave] Leave (ends)

### Node 11: aftermath, requester Ivo Brinby (he/him, labourer), furious
Intent: You found out the hunter let Ari Karric walk for money. Be angry.

- (template: no generated line passed)
  -> [leave] Leave (ends)

### Node 12: aftermath, kin Dara Torett (he/him, mechanic), vengeful
Intent: The hunter killed Ari Karric. Make him feel it, and say what Ari Karric was to you.

- "You didn't remember Ari Karric. I do."
- "You gave Ari Karric to the Ledger. I'm taking you down."
  -> [leave] Walk on (node 10)

### Node 13: aftermath, kin Dara Torett (he/him, mechanic), grieving
Intent: The hunter took Ari Karric to the Ledger. Curse him or beg for Ari Karric.

- "Ari Karric is my friend, but the Ledger won't let us stay."
- "Ari Karric deserves a fair fight, but the system won't let us win."
  -> [leave] Walk on (node 9)


## Crowd barks

**Pell Brinik** (they/them, labourer, Foundation; behind on Ledger payments)

- bark.idle: "Shift's done and I'm still hungry. No one's watching me eat."
- bark.spots_ren: (template)
- bark.recognises_ren: "I’m nobody, Ren. Keep walking."
- bark.recognises_ren: "He let Ilse Ivelett go for a bribe. Don’t let him near me."
**Hale Sallow** (he/him, water tech, Foundation; shaken by something recent)

- bark.idle: (template)
- bark.spots_ren: (template)
- bark.recognises_ren: "I saw him coming, steady as a shift in the board."
- bark.recognises_ren: "He’s climbing, like the rest of us—except he’s not walking."
**Teza Wickvale** (they/them, mechanic, Foundation; shaken by something recent)

- bark.idle: "Shift's done and I'm still hungry. No lunch for days."
- bark.spots_ren: "Keep moving, not looking. Not here."
- bark.spots_ren: "The board's changed. Someone's got a marker on me."
- bark.recognises_ren: "I’m nobody, Ren. You think you’re the only one who’s ever walked this far?"
- bark.recognises_ren: "I heard he killed Oro Pryvale. You’d better watch your step, or you’ll be next."
**Teza Falett** (he/him, medic, The Undertrack; shaken by something recent)

- bark.idle: "Shift's done and I'm still hungry. Why didn't they feed me?"
- bark.spots_ren: "The board's gone quiet. I wonder if they're watching us."
- bark.spots_ren: "Shifts are tighter than ever. I don't know why."
- bark.recognises_ren: "I heard he let Ilse Ivelett go for a bribe. The price is too high."
- bark.recognises_ren: "The board doesn't care about friends. They only care about profit."
