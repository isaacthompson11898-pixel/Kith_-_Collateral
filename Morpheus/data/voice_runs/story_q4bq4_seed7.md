
## Contract 113 (accepted): a story about whether the law is fair to the poor

There is a Ledger contract on Quin Eskric for theft, on The Undertrack. Theme: justice.

### Node 0 (entry): hook, requester Teza Tormar (he/him, hunter), asks
Intent: Ask the hunter to take the contract on Quin Eskric. Your reason is in FACTS; add nothing to it.

- (template: no generated line passed)
  -> [accept] Take the contract (node 1)
  -> [decline] Not my problem (ends)

### Node 1: search, witness Yara Wickric (she/her, labourer), refuses
Intent: Refuse to tell the hunter anything about Quin Eskric. Make it clear why: Quin Eskric is one of yours.

- "Quin Eskric is a friend of mine. I don’t trust the Ledger with that."
- "Quin Eskric is a friend. The Ledger’s got no right to that."
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Volk Corvale (she/her, clerk), trade
Intent: Say you'll tell the hunter where Quin Eskric went if he brings your level some medicine. Don't give the place yet.

- "I know where Quin Eskric went if you bring some medicine to the board."
- "You want medicine? I'll tell you where Quin Eskric is if you bring it up."
  -> [fetch] Bring medicine (node 3)
  -> [question] Ask someone else (node 4)

### Node 3: search, witness Volk Corvale (she/her, clerk), tells
Intent: The hunter brought the medicine. Keep your word: tell him Quin Eskric went to the Undertrack.

- "The Undertrack, Quin Eskric was. You said you'd bring the medicine."
  -> [track] Head to the Undertrack (node 5)

### Node 4: search, witness Bex Torton (he/him, clerk), stale
Intent: Tell the hunter Quin Eskric was on Foundation, but that was days ago.

- "I saw Quin Eskric on Foundation, but that was days ago."
- "Where was Quin Eskric? Days back, on Foundation."
  -> [track] Head to Foundation (node 5)
  -> [question] Ask someone else (node 5)

### Node 5: confront, mark Quin Eskric (they/them, labourer), runs
Intent: Panic and run: a shout, no threats, no explanations.

- "They'll come for the mark first, no choice."
- "Rations are gone, and the purifier's broken."
  -> [track] Give chase (node 6)

### Node 6: confront, mark Quin Eskric (they/them, labourer), begs
Intent: Beg the hunter to let you go, and say why it matters.

- "You think you're the dog? I'm the one they'll hang for theft."
- "They'll sell my name for a pot of water. Don't make me lose that."
  -> [capture] Bring them in alive (node 8)
  -> [kill] Kill them (node 13)
  -> [question] Hear them out (node 7)

### Node 7: confront, mark Quin Eskric (they/them, labourer), offers
Intent: Offer the hunter ₡456 to let you go. Make it sound like everything you have.

- "Take ₡456 and let me go. I’ve sold my last rations to the board."
- "The ₡456 is all I’ve got. The purifier’s broken, and the water’s gone."
  -> [take_bribe] Take the money (node 9)
  -> [refuse] No deal (node 6)

### Node 8: resolution, mark Quin Eskric (they/them, labourer), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "You'll never get past the purifier, Vale."
- "The Ledger's got me, but you're not the one who'll pay."
  -> [leave] Hand them to the Ledger (node 14)

### Node 9: resolution, mark Quin Eskric (they/them, labourer), relieved
Intent: The hunter took your money and let you go. Thank him or warn him as you slip away.

- "I paid and I'm free. You better not think that's the end."
- "I'm free, but I'm not gone. You better watch your back."
  -> [leave] Let them go (node 12)

### Node 10: aftermath, requester Teza Tormar (he/him, hunter), satisfied
Intent: React to Quin Eskric being brought in alive: relief or grim satisfaction.

- "You got Quin Eskric? Let the board know."
- "Quin Eskric is in. Take the price."
  -> [leave] Leave (ends)

### Node 11: aftermath, requester Teza Tormar (he/him, hunter), cold
Intent: Quin Eskric is dead. Show cold approval.

- "The price's right. Quin Eskric was worth it."
- "I put the contract on Quin Eskric. No need to ask."
  -> [leave] Leave (ends)

### Node 12: aftermath, requester Teza Tormar (he/him, hunter), furious
Intent: You found out the hunter let Quin Eskric walk for money. Be angry.

- "I put the contract on Quin Eskric. You think that’s fair?"
- "You took a job for money? You sold justice to the Ledger?"
  -> [leave] Leave (ends)

### Node 13: aftermath, kin Zed Dunwell (she/her, labourer), vengeful
Intent: The hunter killed Quin Eskric. Make him feel it, and say what Quin Eskric was to you.

- "You took Quin Eskric from the lift. You left them hanging."
- "You killed Quin Eskric for a fee. I’m not taking that."
  -> [leave] Walk on (node 11)

### Node 14: aftermath, kin Zed Dunwell (she/her, labourer), grieving
Intent: The hunter took Quin Eskric to the Ledger. Curse him or beg for Quin Eskric.

- "Quin Eskric is family, not a mark. You'll regret this."
- "Quin Eskric is family. Don't make me call the board."
  -> [leave] Walk on (node 10)


## Contract 115 (posted): a story about whether the law is fair to the poor

There is a Ledger contract on Ari Karric for theft, on The Undertrack. Theme: justice.

### Node 0 (entry): hook, requester Ivo Brinby (he/him, labourer), asks
Intent: Ask the hunter to take the contract on Ari Karric. Your reason is in FACTS; add nothing to it.

- "I put the contract on Ari Karric. Somebody has to answer for it."
  -> [accept] Take the contract (node 1)
  -> [decline] Not my problem (ends)

### Node 1: search, witness Yara Wickric (she/her, labourer), stale
Intent: Tell the hunter Ari Karric was on the Undertrack, but that was days ago.

- "I saw Ari Karric on the Undertrack, but that was long ago."
- "Where was Ari Karric? Days back, on the Undertrack."
  -> [track] Head to the Undertrack (node 4)
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Hale Morow (he/him, water tech), refuses
Intent: Refuse to tell the hunter anything about Ari Karric. Make it clear why: Ari Karric is one of yours.

- "Ari Karric is a friend. Don't waste your time, Ren."
- "Ari Karric is one of us. You don’t need to hunt him."
  -> [question] Ask someone else (node 3)

### Node 3: search, witness Ivo Brinby (he/him, labourer), stale
Intent: Tell the hunter Ari Karric was on the Undertrack, but that was days ago.

- "The Undertrack was where Ari Karric was days back, but that was days ago."
- "I saw Ari Karric on the Undertrack, but that was days back."
  -> [track] Head to the Undertrack (node 4)
  -> [question] Ask someone else (node 4)

### Node 4: confront, mark Ari Karric (she/her, water tech), runs
Intent: Panic and run: a shout, no threats, no explanations.

- "They’ll come for the marker first."
- "You’ll get your rations, but not my water."
  -> [track] Give chase (node 5)

### Node 5: confront, mark Ari Karric (she/her, water tech), bitter
Intent: Give up with one bitter line about why you did it.

- "You think you're smart? You're just another theft to them."
- "You want me? I was never yours to begin with."
  -> [capture] Bring them in alive (node 7)
  -> [kill] Kill them (node 12)
  -> [question] Hear them out (node 6)

### Node 6: confront, mark Ari Karric (she/her, water tech), offers
Intent: Offer the hunter ₡456 to let you go. Make it sound like everything you have.

- "₡456, hunter. I’ve got nothing but that."
- "₡456, take it. The Ledger’s not coming after me."
  -> [take_bribe] Take the money (node 8)
  -> [refuse] No deal (node 5)

### Node 7: resolution, mark Ari Karric (she/her, water tech), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "The board's got a mark on me, Ren."
- "I'm not running, but the Ledger's got me."
  -> [leave] Hand them to the Ledger (node 13)

### Node 8: resolution, mark Ari Karric (she/her, water tech), relieved
Intent: The hunter took your money and let you go. Thank him or warn him as you slip away.

- "You think you're free? You paid for a lie."
- "The board doesn't care about your debt."
  -> [leave] Let them go (node 11)

### Node 9: aftermath, requester Ivo Brinby (he/him, labourer), satisfied
Intent: React to Ari Karric being brought in alive: relief or grim satisfaction.

- "You got Ari Karric? I’ll take the shift."
- "You got Ari Karric? The board’s waiting."
  -> [leave] Leave (ends)

### Node 10: aftermath, requester Ivo Brinby (he/him, labourer), cold
Intent: Ari Karric is dead. Show cold approval.

- "The Ledger’s got its man. Ari Karric is gone."
- "I did what was needed. Ari Karric is dead."
  -> [leave] Leave (ends)

### Node 11: aftermath, requester Ivo Brinby (he/him, labourer), furious
Intent: You found out the hunter let Ari Karric walk for money. Be angry.

- "I put the contract on Ari Karric. You think that’s fair?"
- "You took money for letting Ari Karric go? What’s next?"
  -> [leave] Leave (ends)

### Node 12: aftermath, kin Dara Torett (he/him, mechanic), vengeful
Intent: The hunter killed Ari Karric. Make him feel it, and say what Ari Karric was to you.

- "You think Ari Karric was a friend? You killed the one who saved you."
- "I knew Ari Karric better than you. You took the one who helped you rise."
  -> [leave] Walk on (node 10)

### Node 13: aftermath, kin Dara Torett (he/him, mechanic), grieving
Intent: The hunter took Ari Karric to the Ledger. Curse him or beg for Ari Karric.

- "Ari Karric is my friend, but you took them to the Ledger?!"
- "I didn’t know Ari Karric was a thief, but you brought them up!"
  -> [leave] Walk on (node 9)


## Crowd barks

**Pell Brinik** (they/them, labourer, Foundation; behind on Ledger payments)

- bark.idle: "Purifier's broken again. Can't afford another shift."
- bark.idle: "Rations get skinnier every day. Ledger don't care."
- bark.spots_ren: "You better not be late. Ledger's got a lot of teeth."
- bark.spots_ren: "Shift's on the board. Don't make me mark your name."
- bark.recognises_ren: "You heard wrong, Ilse Ivelett. I'm not a mark."
- bark.recognises_ren: "Ren, you better not be here. That's not your call."
**Hale Sallow** (he/him, water tech, Foundation; shaken by something recent)

- bark.idle: "Water's low. I'll have to go higher for a while."
- bark.spots_ren: "Shift. The Ledger's dog. Not here."
- bark.spots_ren: "Water's thin. Stay away."
- bark.recognises_ren: "You heard about Ilse Ivelett? I didn't forget."
- bark.recognises_ren: "That was you, Ren. You let that one go."
**Teza Wickvale** (they/them, mechanic, Foundation; shaken by something recent)

- bark.idle: (template)
- bark.spots_ren: "You think you're the only one with a marker?"
- bark.spots_ren: "Shift. Don't let him see the board."
- bark.recognises_ren: "I heard he killed Oro Pryvale. You better not forget that."
- bark.recognises_ren: "That's what you did, Ren. You better not forget."
**Teza Falett** (he/him, medic, The Undertrack; shaken by something recent)

- bark.idle: (template)
- bark.spots_ren: (template)
- bark.recognises_ren: "You remember Ilse Ivelett? I heard he let him go for a bribe."
- bark.recognises_ren: "That's not the first time Ren's made a mistake."
