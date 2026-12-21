
## Contract 113 (accepted): a story about who profits when others go without

There is a Ledger contract on Quin Eskric for theft. Theme: greed.

### Node 0 (entry): search, witness Yara Wickric (she/her, labourer), refuses
Intent: Refuse to tell the hunter anything about Quin Eskric, and make it clear you protect Quin Eskric.

- "Quin Eskric is a friend. You’d better not ask about them."
- "Quin Eskric is a friend. Don’t make me regret this."
  -> [question] Ask someone else (node 1)

### Node 1: search, witness Volk Corvale (she/her, clerk), stale
Intent: Tell the hunter Quin Eskric was on the Undertrack, but that was days ago.

- "They were on the Undertrack, but that was days back. You’ll find 'em there if you look."
- "I saw Quin Eskric at the Undertrack, days ago. You’ll know where they are now."
  -> [track] Head to the Undertrack (node 3)
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Bex Torton (he/him, clerk), stale
Intent: Tell the hunter Quin Eskric was on Foundation, but that was days ago.

- "They were on Foundation, but that was days back. I saw them there."
- "Days ago, Quin Eskric was on Foundation. You know where."
  -> [track] Head to Foundation (node 13)
  -> [leave] Drop it for now (ends)

### Node 3: confront, mark Quin Eskric (they/them, labourer), runs
Intent: Panic and run: a shout, no threats, no explanations.

- "They'll come for me if you don't move."
- "I'm not worth the Ledger's attention."
  -> [track] Give chase (node 4)

### Node 4: confront, mark Quin Eskric (they/them, labourer), begs
Intent: Beg the hunter to let you go, and say why it matters.

- "You think you're the only one who's been stolen from?"
- "My family needs me more than you need your contract."
  -> [capture] Bring them in alive (node 6)
  -> [kill] Kill them (node 11)
  -> [question] Hear them out (node 5)

### Node 5: confront, mark Quin Eskric (they/them, labourer), offers
Intent: Offer the hunter ₡456 to let you go. Make it sound like everything you have.

- (template: no generated line passed)
  -> [take_bribe] Take the money (node 7)
  -> [capture] No deal: Bring them in alive (node 6)
  -> [kill] No deal: Kill them (node 11)

### Node 6: resolution, mark Quin Eskric (they/them, labourer), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "You'll never get a word in eddies, Ren."
- "The Ledger's got me, but you're not the one who'll pay."
  -> [leave] Hand them to the Ledger (node 12)

### Node 7: resolution, mark Quin Eskric (they/them, labourer), relieved
Intent: You paid and the hunter is letting you go. Slip away with one line: thanks, or a warning to keep quiet.

- "Thanks, but I’ll be watchin’ you from the next level."
- "You think you’re clear? I’ve got eyes in the cracks."
  -> [leave] Let them go (node 10)

### Node 8: aftermath, requester Teza Tormar (he/him, hunter), satisfied
Intent: React to Quin Eskric being brought in alive: relief or grim satisfaction.

- "You got Quin Eskric? Let the Ledger take their chance."
- "You got Quin Eskric? I'll take the fall for that."
  -> [leave] Leave (ends)

### Node 9: aftermath, requester Teza Tormar (he/him, hunter), cold
Intent: Quin Eskric is dead. Show cold approval.

- (template: no generated line passed)
  -> [leave] Leave (ends)

### Node 10: aftermath, requester Teza Tormar (he/him, hunter), furious
Intent: You found out the hunter let Quin Eskric walk for money. Be angry.

- "You think you're above the Ledger? You're not."
- "You let Quin Eskric go for money? You're worse than the Ledger."
  -> [leave] Leave (ends)

### Node 11: aftermath, kin Zed Dunwell (she/her, labourer), vengeful
Intent: The hunter killed Quin Eskric. Make him feel it, and say what Quin Eskric was to you.

- "You took Quin Eskric from the streets, not the Ledger's hands. You knew they were family."
- "You didn’t hunt Quin Eskric for the Ledger. You hunted them for the fear in their eyes."
  -> [leave] Walk on (node 9)

### Node 12: aftermath, kin Zed Dunwell (she/her, labourer), grieving
Intent: The hunter took Quin Eskric to the Ledger. Curse him or beg for Quin Eskric.

- "Quin Eskric is family, not a thief. You took them, Ren."
- "You broke Quin Eskric, not them. Don’t make me beg."
  -> [leave] Walk on (node 8)

### Node 13: search, witness Gil Dunvale (she/her, labourer), cold
Intent: Tell the hunter you haven't seen Quin Eskric around here.

- "Quin Eskric ain't been here no more than me."
- "Where'd Quin Eskric go? You think I know?"
  -> [leave] Drop it for now (ends)


## Contract 115 (posted): a story about who profits when others go without

There is a Ledger contract on Ari Karric for theft. Theme: greed.

### Node 0 (entry): hook, requester Ivo Brinby (he/him, labourer), asks
Intent: Ask the hunter to take the contract on Ari Karric. Your reason is in FACTS; add nothing to it.

- "Ari Karric got fat while we went hungry. Take the contract."
  -> [accept] Take the contract (node 1)
  -> [decline] Not my problem (ends)

### Node 1: search, witness Yara Wickric (she/her, labourer), stale
Intent: Tell the hunter Ari Karric was on the Undertrack, but that was days ago.

- "I saw Ari Karric on the Undertrack, but it's been days."
- "Where was Ari Karric? Days ago, on the Undertrack."
  -> [track] Head to the Undertrack (node 4)
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Hale Morow (he/him, water tech), refuses
Intent: Refuse to tell the hunter anything about Ari Karric, and make it clear you protect Ari Karric.

- "Ari Karric got me out of the water. You don’t need that."
- "Ari Karric is my sister. You’re not her brother."
  -> [question] Ask someone else (node 3)

### Node 3: search, witness Dara Torett (he/him, mechanic), refuses
Intent: Refuse to tell the hunter anything about Ari Karric, and make it clear you protect Ari Karric.

- "Ari Karric never sold out her own. You don’t need that from me."
- "Ari Karric is a friend. You’re not qualified to ask that."
  -> [leave] Drop it for now (ends)

### Node 4: confront, mark Ari Karric (she/her, water tech), runs
Intent: Panic and run: a shout, no threats, no explanations.

- "They'll come for you, no matter where you run."
- "The Ledger's got a grudge, and it's a good one."
  -> [track] Give chase (node 5)

### Node 5: confront, mark Ari Karric (she/her, water tech), bitter
Intent: Give up with one bitter line about why you did it.

- "They want me for theft. I took what I could while I could."
- "I did what I had to. The Ledger’s dogs don’t understand the rain."
  -> [capture] Bring them in alive (node 7)
  -> [kill] Kill them (node 12)
  -> [question] Hear them out (node 6)

### Node 6: confront, mark Ari Karric (she/her, water tech), offers
Intent: Offer the hunter ₡456 to let you go. Make it sound like everything you have.

- "₡456, hunter. I’ve got nothing left to give."
- "₡456, take it. The Ledger’s not coming after me."
  -> [take_bribe] Take the money (node 8)
  -> [capture] No deal: Bring them in alive (node 7)
  -> [kill] No deal: Kill them (node 12)

### Node 7: resolution, mark Ari Karric (she/her, water tech), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "You're not the first to walk this path, Ren."
- "The Ledger's got a hold of me, that's all."
  -> [leave] Hand them to the Ledger (node 13)

### Node 8: resolution, mark Ari Karric (she/her, water tech), relieved
Intent: You paid and the hunter is letting you go. Slip away with one line: thanks, or a warning to keep quiet.

- "Thanks, but I'll be watchin' you."
- "You think you're free? You're not."
  -> [leave] Let them go (node 11)

### Node 9: aftermath, requester Ivo Brinby (he/him, labourer), satisfied
Intent: React to Ari Karric being brought in alive: relief or grim satisfaction.

- "You got Ari Karric? Let the Ledger take it."
- "You got Ari Karric? Time to move on."
  -> [leave] Leave (ends)

### Node 10: aftermath, requester Ivo Brinby (he/him, labourer), cold
Intent: Ari Karric is dead. Show cold approval.

- "I put the contract on Ari Karric. The hunter killed them."
- "You got what you wanted. Ari Karric is dead and the Ledger’s satisfied."
  -> [leave] Leave (ends)

### Node 11: aftermath, requester Ivo Brinby (he/him, labourer), furious
Intent: You found out the hunter let Ari Karric walk for money. Be angry.

- "You let Ari Karric walk for money? That’s the last thing I need."
- "You’re a fool, Ren. You let Ari Karric walk for a bribe."
  -> [leave] Leave (ends)

### Node 12: aftermath, kin Dara Torett (he/him, mechanic), vengeful
Intent: The hunter killed Ari Karric. Make him feel it, and say what Ari Karric was to you.

- (template: no generated line passed)
  -> [leave] Walk on (node 10)

### Node 13: aftermath, kin Dara Torett (he/him, mechanic), grieving
Intent: The hunter took Ari Karric to the Ledger. Curse him or beg for Ari Karric.

- "Ari Karric is my friend, and you let her go to the Ledger."
- "Ari Karric is my friend, and you ran with the Ledger."
  -> [leave] Walk on (node 9)


## Crowd barks

**Pell Brinik** (they/them, labourer, Foundation; behind on Ledger payments)

- bark.idle: "Rations get skimpy. I'll have to ration myself."
- bark.idle: "Shift's done. Time to check the Ledger."
- bark.spots_ren: "You better not be late. Ledger's got a tooth for that."
- bark.spots_ren: "That's not your problem. Stay out of my way."
- bark.recognises_ren: "You let Ilse Ivelett go for a bribe? That's why you're here."
- bark.recognises_ren: "I heard you let Ilse Ivelett go. Don't make me regret this."
**Hale Sallow** (he/him, water tech, Foundation; shaken by something recent)

- bark.idle: (template)
- bark.spots_ren: "Ledger's dog. Somebody's night just got worse."
- bark.recognises_ren: "You let Ilse Ivelett go for a bribe. That’s not forgotten."
- bark.recognises_ren: "I heard you let Ilse Ivelett go. You think I’m blind?"
**Teza Wickvale** (they/them, mechanic, Foundation; shaken by something recent)

- bark.idle: "The Ledger's still hungry. I'll feed it something else."
- bark.idle: "Rations got thinner. I'll have to ration myself too."
- bark.spots_ren: "You got that look. Ledger's got a tooth in your back."
- bark.recognises_ren: "You heard me kill Oro Pryvale? I'm not the one who fell."
- bark.recognises_ren: "I saw the mark on your arm. You don't forget that."
**Teza Falett** (he/him, medic, The Undertrack; shaken by something recent)

- bark.idle: "Ration day's here again. I'll miss my sister more than I should."
- bark.idle: "Water's getting pricier. I'll have to check the Ledger's new list."
- bark.spots_ren: (template)
- bark.recognises_ren: "You let Ilse Ivelett go for a bribe. That's not something you forget."
- bark.recognises_ren: "I heard you let Ilse Ivelett go. You better be careful."
