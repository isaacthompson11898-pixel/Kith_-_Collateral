
## Contract 113 (accepted): a story about who profits when others go without

There is a Ledger contract on Quin Eskric for theft. Theme: greed.

### Node 0 (entry): search, witness Yara Wickric (she/her, labourer), refuses
Intent: Refuse to tell the hunter anything about Quin Eskric, and make it clear you protect Quin Eskric.

- "Quin Eskric is safe, but I can't tell you. You'll have to ask them yourself."
- "I don't sell out my own. Quin Eskric is worth keeping close."
  -> [question] Ask someone else (node 1)

### Node 1: search, witness Volk Corvale (she/her, clerk), stale
Intent: Tell the hunter Quin Eskric was on the Undertrack, but that was days ago.

- (template, nothing passed) "Quin Eskric was on the Undertrack, but that was days back."
  -> [track] Head to the Undertrack (node 3)
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Bex Torton (he/him, clerk), stale
Intent: Tell the hunter Quin Eskric was on Foundation, but that was days ago.

- (template, nothing passed) "Quin Eskric was on Foundation, but that was days back."
  -> [track] Head to Foundation (node 13)
  -> [leave] Drop it for now (ends)

### Node 3: confront, mark Quin Eskric (they/them, labourer), runs
Intent: Panic and run: a shout, no threats, no explanations.

- (authored) "No. Not me. Not today!"
- (authored) "Hunter! Move!"
  -> [track] Give chase (node 4)

### Node 4: confront, mark Quin Eskric (they/them, labourer), begs
Intent: Beg the hunter to let you go, and say why it matters.

- "My family needs me. The Ledger doesn't care about blood ties."
- "Let them take me. I'll die before I let them keep me."
  -> [capture] Bring them in alive (node 6)
  -> [kill] Kill them (node 11)
  -> [question] Hear them out (node 5)

### Node 5: confront, mark Quin Eskric (they/them, labourer), offers
Intent: Offer the hunter ₡456 to let you go. Make it sound like everything you have.

- "₡456, man. The Ledger won't care."
- "₡456, hunter. You don't owe anything."
  -> [take_bribe] Take the money (node 7)
  -> [capture] No deal: Bring them in alive (node 6)
  -> [kill] No deal: Kill them (node 11)

### Node 6: resolution, mark Quin Eskric (they/them, labourer), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "I'm done. They've got me now."
- "They took my food. I'm starving."
  -> [leave] Hand them to the Ledger (node 12)

### Node 7: resolution, mark Quin Eskric (they/them, labourer), relieved
Intent: You paid and the hunter is letting you go. Slip away with one line: thanks, or a warning to keep quiet.

- "I paid and I'm free. Thanks, Ren."
- "I paid and I'm free. Keep quiet, Vale."
  -> [leave] Let them go (node 10)

### Node 8: aftermath, requester Teza Tormar (he/him, hunter), satisfied
Intent: React to Quin Eskric being brought in alive: relief or grim satisfaction.

- (authored) "Alive. Good. Let the Ledger have Quin Eskric."
- (authored) "So Quin Eskric answers for it. That's all I wanted."
  -> [leave] Leave (ends)

### Node 9: aftermath, requester Teza Tormar (he/him, hunter), cold
Intent: Quin Eskric is dead. Show cold approval.

- (authored) "Quin Eskric's done, then. Good."
- (authored) "That settles it. Don't expect me to mourn."
  -> [leave] Leave (ends)

### Node 10: aftermath, requester Teza Tormar (he/him, hunter), furious
Intent: You found out the hunter let Quin Eskric walk for money. Be angry.

- (authored) "You let Quin Eskric walk for money? I won't forget that."
- (authored) "I paid for a hunter, not a bargain."
  -> [leave] Leave (ends)

### Node 11: aftermath, kin Zed Dunwell (she/her, labourer), vengeful
Intent: The hunter killed Quin Eskric. Make him feel it, and say what Quin Eskric was to you.

- "You took Quin Eskric from the Ledger. I'll take you from the Ledger."
  -> [leave] Walk on (node 9)

### Node 12: aftermath, kin Zed Dunwell (she/her, labourer), grieving
Intent: The hunter took Quin Eskric to the Ledger. Curse him or beg for Quin Eskric.

- "Quin Eskric is they/them; 'you' is the listener."
  -> [leave] Walk on (node 8)

### Node 13: search, witness Gil Dunvale (she/her, labourer), cold
Intent: Tell the hunter you haven't seen Quin Eskric around here.

- "Quin Eskric is gone. I haven't seen them in days."
- "Quin Eskric isn't here. You'd think they'd stay a bit longer."
  -> [leave] Drop it for now (ends)


## Contract 115 (posted): a story about who profits when others go without

There is a Ledger contract on Ari Karric for theft. Theme: greed.

### Node 0 (entry): hook, requester Ivo Brinby (he/him, labourer), asks
Intent: Ask the hunter to take the contract on Ari Karric. Your reason is in FACTS; add nothing to it.

- "Ari Karric is hers, but she's got the Ledger's leash. Bring her in, hunter."
- "Ari Karric stole the last drop of water. Find her before she's gone."
  -> [accept] Take the contract (node 1)
  -> [decline] Not my problem (ends)

### Node 1: search, witness Yara Wickric (she/her, labourer), stale
Intent: Tell the hunter Ari Karric was on the Undertrack, but that was days ago.

- (template, nothing passed) "Ari Karric was on the Undertrack, but that was days back."
  -> [track] Head to the Undertrack (node 4)
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Hale Morow (he/him, water tech), refuses
Intent: Refuse to tell the hunter anything about Ari Karric, and make it clear you protect Ari Karric.

- "Ari Karric is safe here. Don't let them find you."
- "You don't need to know about Ari Karric. She's not worth the Ledger's time."
  -> [question] Ask someone else (node 3)

### Node 3: search, witness Dara Torett (he/him, mechanic), refuses
Intent: Refuse to tell the hunter anything about Ari Karric, and make it clear you protect Ari Karric.

- "Ari Karric isn't a target, but you'll have to look elsewhere."
- "Ari Karric isn't a name you'll find on a ledger."
  -> [leave] Drop it for now (ends)

### Node 4: confront, mark Ari Karric (she/her, water tech), runs
Intent: Panic and run: a shout, no threats, no explanations.

- (authored) "No. Not me. Not today!"
- (authored) "Hunter! Move!"
  -> [track] Give chase (node 5)

### Node 5: confront, mark Ari Karric (she/her, water tech), bitter
Intent: Give up with one bitter line about why you did it.

- "You've got me, but I'm not their dog."
- "I'm just getting by, Ren."
  -> [capture] Bring them in alive (node 7)
  -> [kill] Kill them (node 12)
  -> [question] Hear them out (node 6)

### Node 6: confront, mark Ari Karric (she/her, water tech), offers
Intent: Offer the hunter ₡456 to let you go. Make it sound like everything you have.

- "₡456, keep your face. The Ledger never needs to know."
- "₡456, take it. I can pay."
  -> [take_bribe] Take the money (node 8)
  -> [capture] No deal: Bring them in alive (node 7)
  -> [kill] No deal: Kill them (node 12)

### Node 7: resolution, mark Ari Karric (she/her, water tech), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "The price is right. I'm done."
- "They want me back. I'm not their man."
  -> [leave] Hand them to the Ledger (node 13)

### Node 8: resolution, mark Ari Karric (she/her, water tech), relieved
Intent: You paid and the hunter is letting you go. Slip away with one line: thanks, or a warning to keep quiet.

- "You owe me, Vale."
- "I've paid my debt, see you later."
  -> [leave] Let them go (node 11)

### Node 9: aftermath, requester Ivo Brinby (he/him, labourer), satisfied
Intent: React to Ari Karric being brought in alive: relief or grim satisfaction.

- (authored) "Alive. Good. Let the Ledger have Ari Karric."
- (authored) "So Ari Karric answers for it. That's all I wanted."
  -> [leave] Leave (ends)

### Node 10: aftermath, requester Ivo Brinby (he/him, labourer), cold
Intent: Ari Karric is dead. Show cold approval.

- (authored) "Ari Karric's done, then. Good."
- (authored) "That settles it. Don't expect me to mourn."
  -> [leave] Leave (ends)

### Node 11: aftermath, requester Ivo Brinby (he/him, labourer), furious
Intent: You found out the hunter let Ari Karric walk for money. Be angry.

- (authored) "You let Ari Karric walk for money? I won't forget that."
- (authored) "I paid for a hunter, not a bargain."
  -> [leave] Leave (ends)

### Node 12: aftermath, kin Dara Torett (he/him, mechanic), vengeful
Intent: The hunter killed Ari Karric. Make him feel it, and say what Ari Karric was to you.

- (template, nothing passed) "You don't remember Ari Karric. I do."
  -> [leave] Walk on (node 10)

### Node 13: aftermath, kin Dara Torett (he/him, mechanic), grieving
Intent: The hunter took Ari Karric to the Ledger. Curse him or beg for Ari Karric.

- "Ari Karric is she/her; you are the listener. The Ledger owes her/her food and water."
- "Ari Karric is she/her; you are the listener. The Ledger takes her/her life to get the money."
  -> [leave] Walk on (node 9)


## Crowd barks

**Pell Brinik** (they/them, labourer, Foundation; behind on Ledger payments)

- bark.idle: "Rations are thin, but I'll see you at the market."
- bark.idle: "I need a week off, not a punishment."
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You're not the one who owes the Ledger, Vale."
- bark.recognises_ren: "I'm behind on payments, Vale. Don't want to get caught."
**Hale Sallow** (he/him, water tech, Foundation; shaken by something recent)

- bark.idle: "Water's low, but I'm fine."
- bark.idle: "Rations thin, but I'm still alive."
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You let Ilse Ivelett go for a bribe. I'll make sure you remember."
- bark.recognises_ren: "I heard you let Ilse Ivelett go for a bribe. You'll pay for that."
**Teza Wickvale** (they/them, mechanic, Foundation; shaken by something recent)

- bark.idle: "Water's gone dry, but I'm still thirsty."
- bark.idle: "I need a break, but the shift's just starting."
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You don't forget, Ren. I'm not here to talk."
- bark.recognises_ren: "The Ledger's got a price on you. You're not safe here."
**Zed Lomett** (she/her, grower, Foundation; getting by)

- bark.idle: (template)
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You don't forget, Vale. You know what you did."
- bark.recognises_ren: "You're not the only one who's got a price."
