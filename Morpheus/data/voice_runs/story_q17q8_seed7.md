
## Contract 113 (accepted): a story about whether the law is fair to the poor

There is a Ledger contract on Quin Eskric for theft, on The Undertrack. Theme: justice.

### Node 0 (entry): hook, requester Teza Tormar (he/him, hunter), asks
Intent: Ask the hunter to take the contract on Quin Eskric. Your reason is in FACTS; add nothing to it.

- "Quin Eskric is the reason I'm here, but I need you to take the contract."
- "I put the contract on Quin Eskric, and they'll pay for it."
  -> [accept] Take the contract (node 1)
  -> [decline] Not my problem (ends)

### Node 1: search, witness Yara Wickric (she/her, labourer), refuses
Intent: Refuse to tell the hunter anything about Quin Eskric. Make it clear why: Quin Eskric is one of yours.

- "Quin Eskric is a friend, but I can't share them with you. You're one of the Ledger's dogs."
- "I don't sell out my own. Quin Eskric is a friend, but I won't let you take them."
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Volk Corvale (she/her, clerk), trade
Intent: Say you'll tell the hunter where Quin Eskric went if he brings your level some medicine. Don't give the place yet.

- "Get me medicine and I'll show you the path Quin Eskric took."
- "I know where Quin Eskric went. Bring me medicine and I'll tell you."
  -> [fetch] Bring medicine (node 3)
  -> [question] Ask someone else (node 4)

### Node 3: search, witness Volk Corvale (she/her, clerk), tells
Intent: The hunter brought the medicine. Keep your word: tell him Quin Eskric went to the Undertrack.

- "The Undertrack, I saw Quin Eskric."
- "The Undertrack, you brought the medicine, so here it is."
  -> [track] Head to the Undertrack (node 5)

### Node 4: search, witness Bex Torton (he/him, clerk), stale
Intent: Tell the hunter Quin Eskric was on Foundation, but that was days ago.

- (template: no generated line passed)
  -> [track] Head to Foundation (node 5)
  -> [question] Ask someone else (node 5)

### Node 5: confront, mark Quin Eskric (they/them, labourer), runs
Intent: Panic and run: a shout, no threats, no explanations.

- "The board's got my name on it."
- "I'm not worth a purifier's price."
  -> [track] Give chase (node 6)

### Node 6: confront, mark Quin Eskric (they/them, labourer), begs
Intent: Beg the hunter to let you go, and say why it matters.

- "They want me for theft, I didn't have a choice."
- "My family needs me, Ren. It's not just the Ledger."
  -> [capture] Bring them in alive (node 8)
  -> [kill] Kill them (node 13)
  -> [question] Hear them out (node 7)

### Node 7: confront, mark Quin Eskric (they/them, labourer), offers
Intent: Offer the hunter ₡456 to let you go. Make it sound like everything you have.

- "₡456, thief. The Ledger never needs to know."
- "₡456, price. Water's gone, rations are scarce."
  -> [take_bribe] Take the money (node 9)
  -> [refuse] No deal (node 6)

### Node 8: resolution, mark Quin Eskric (they/them, labourer), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "The Ledger has me, Ren. No more shifts."
- "I'm done, Vale. No more work."
  -> [leave] Hand them to the Ledger (node 14)

### Node 9: resolution, mark Quin Eskric (they/them, labourer), relieved
Intent: The hunter took your money and let you go. Thank him or warn him as you slip away.

- "The ledger's got me now."
- "I'm out, but not free."
  -> [leave] Let them go (node 12)

### Node 10: aftermath, requester Teza Tormar (he/him, hunter), satisfied
Intent: React to Quin Eskric being brought in alive: relief or grim satisfaction.

- "The Ledger has him. I'll see him soon."
- "He's alive. That's the price of the contract."
  -> [leave] Leave (ends)

### Node 11: aftermath, requester Teza Tormar (he/him, hunter), cold
Intent: Quin Eskric is dead. Show cold approval.

- "The Ledger's board wants Quin Eskric dead."
- "I'll take the contract from Quin Eskric."
  -> [leave] Leave (ends)

### Node 12: aftermath, requester Teza Tormar (he/him, hunter), furious
Intent: You found out the hunter let Quin Eskric walk for money. Be angry.

- "I put the contract on Quin Eskric. You let him go."
- "You took the contract on Quin Eskric—why?"
  -> [leave] Leave (ends)

### Node 13: aftermath, kin Zed Dunwell (she/her, labourer), vengeful
Intent: The hunter killed Quin Eskric. Make him feel it, and say what Quin Eskric was to you.

- "Quin Eskric is family, and I'll make sure you pay for that."
- "You sold Quin Eskric for a fee, but I'm doing you for free."
  -> [leave] Walk on (node 11)

### Node 14: aftermath, kin Zed Dunwell (she/her, labourer), grieving
Intent: The hunter took Quin Eskric to the Ledger. Curse him or beg for Quin Eskric.

- "Quin Eskric is family, but the Ledger wants her back."
- "Quin Eskric is worth more than a shift."
  -> [leave] Walk on (node 10)


## Contract 115 (posted): a story about whether the law is fair to the poor

There is a Ledger contract on Ari Karric for theft, on The Undertrack. Theme: justice.

### Node 0 (entry): hook, requester Ivo Brinby (he/him, labourer), asks
Intent: Ask the hunter to take the contract on Ari Karric. Your reason is in FACTS; add nothing to it.

- "Ari Karric is the reason I'm here, hunter. They want them taken care of."
- "Ari Karric got away with something big. Let's get them."
  -> [accept] Take the contract (node 1)
  -> [decline] Not my problem (ends)

### Node 1: search, witness Yara Wickric (she/her, labourer), stale
Intent: Tell the hunter Ari Karric was on the Undertrack, but that was days ago.

- (template: no generated line passed)
  -> [track] Head to the Undertrack (node 4)
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Hale Morow (he/him, water tech), refuses
Intent: Refuse to tell the hunter anything about Ari Karric. Make it clear why: Ari Karric is one of yours.

- "Ari Karric is a friend, but I can't tell you anything about them. You're one of mine."
- "Ari Karric is a friend, but I can't share their location. You're one of mine."
  -> [question] Ask someone else (node 3)

### Node 3: search, witness Ivo Brinby (he/him, labourer), stale
Intent: Tell the hunter Ari Karric was on the Undertrack, but that was days ago.

- (template: no generated line passed)
  -> [track] Head to the Undertrack (node 4)
  -> [question] Ask someone else (node 4)

### Node 4: confront, mark Ari Karric (she/her, water tech), runs
Intent: Panic and run: a shout, no threats, no explanations.

- "The board's got me on the run."
- "I'm out of rations, but not out of fight."
  -> [track] Give chase (node 5)

### Node 5: confront, mark Ari Karric (she/her, water tech), bitter
Intent: Give up with one bitter line about why you did it.

- "It's not just the money. It's the board."
- "I'm just a water runner, not a hero."
  -> [capture] Bring them in alive (node 7)
  -> [kill] Kill them (node 12)
  -> [question] Hear them out (node 6)

### Node 6: confront, mark Ari Karric (she/her, water tech), offers
Intent: Offer the hunter ₡456 to let you go. Make it sound like everything you have.

- "I can pay ₡456. Tell them I got away."
  -> [take_bribe] Take the money (node 8)
  -> [refuse] No deal (node 5)

### Node 7: resolution, mark Ari Karric (she/her, water tech), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "The Ledger has me. It's over."
- "Water's scarce. The board's got no mercy."
  -> [leave] Hand them to the Ledger (node 13)

### Node 8: resolution, mark Ari Karric (she/her, water tech), relieved
Intent: The hunter took your money and let you go. Thank him or warn him as you slip away.

- "You owe me the lift, Vale."
- "The board says you're clean, but I see the marker."
  -> [leave] Let them go (node 11)

### Node 9: aftermath, requester Ivo Brinby (he/him, labourer), satisfied
Intent: React to Ari Karric being brought in alive: relief or grim satisfaction.

- "You're alive? That's a marker."
  -> [leave] Leave (ends)

### Node 10: aftermath, requester Ivo Brinby (he/him, labourer), cold
Intent: Ari Karric is dead. Show cold approval.

- "The board wants Ari Karric dead. I'll show them."
- "I'll take Ari Karric down. No mercy."
  -> [leave] Leave (ends)

### Node 11: aftermath, requester Ivo Brinby (he/him, labourer), furious
Intent: You found out the hunter let Ari Karric walk for money. Be angry.

- "You owe the Ledger, Ari Karric. The board's got a mark on you."
- "The lift's down, but the rations are gone. You're stuck."
  -> [leave] Leave (ends)

### Node 12: aftermath, kin Dara Torett (he/him, mechanic), vengeful
Intent: The hunter killed Ari Karric. Make him feel it, and say what Ari Karric was to you.

- "Ari Karric is my friend, but the Ledger wants them gone. You took them for a fee."
- "You killed Ari Karric and made me pay. That's why I'm here."
  -> [leave] Walk on (node 10)

### Node 13: aftermath, kin Dara Torett (he/him, mechanic), grieving
Intent: The hunter took Ari Karric to the Ledger. Curse him or beg for Ari Karric.

- "Ari Karric is my friend, but the Ledger wants him back."
- "The board wants Ari Karric back. I can't let them take him."
  -> [leave] Walk on (node 9)


## Crowd barks

**Pell Brinik** (they/them, labourer, Foundation; behind on Ledger payments)

- bark.idle: (template)
- bark.spots_ren: "Ledger's rules are tight, but I'll see you soon."
- bark.spots_ren: "Shifts are short, but I'm not running late."
- bark.recognises_ren: "I'm nobody, Ren. Keep walking."
- bark.recognises_ren: "I'm behind on the Ledger. Keep moving."
**Hale Sallow** (he/him, water tech, Foundation; shaken by something recent)

- bark.idle: (template)
- bark.spots_ren: "Water's thin. Rations are gone."
- bark.spots_ren: "The board's heavy. Marker's sharp."
- bark.recognises_ren: "The board knows what he did. They'll remember."
- bark.recognises_ren: "He's climbing up, but he's not coming back."
**Teza Wickvale** (they/them, mechanic, Foundation; shaken by something recent)

- bark.idle: (template)
- bark.spots_ren: "Shifts are shorter now. Not enough rations."
- bark.spots_ren: "Water's gone. The purifier's broken."
- bark.recognises_ren: "That's Ren. He's climbing up."
- bark.recognises_ren: "I'm nobody, Ren. Keep walking."
**Teza Falett** (he/him, medic, The Undertrack; shaken by something recent)

- bark.idle: (template)
- bark.spots_ren: "The Ledger's price is up. I wonder if they'll take the cart."
- bark.spots_ren: "The purifier's broken. I need to find a way to keep going."
- bark.recognises_ren: "The board's got a price on him now."
- bark.recognises_ren: "I'm nobody, Ilse Ivelett. Keep walking."
