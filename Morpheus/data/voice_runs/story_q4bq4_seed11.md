
## Contract 98 (accepted): a story about whether the law is fair to the poor

There is a Ledger contract on Sev Sallow for theft, on Foundation. Theme: justice.

### Node 0 (entry): hook, requester Yara Oster (she/her, chemist), asks
Intent: Ask the hunter to take the contract on Sev Sallow. Your reason is in FACTS; add nothing to it.

- (template: no generated line passed)
  -> [accept] Take the contract (node 1)
  -> [decline] Not my problem (ends)

### Node 1: search, witness Yara Oster (she/her, chemist), stale
Intent: Tell the hunter Sev Sallow was on Foundation, but that was days ago.

- "Foundation was where Sev Sallow was days back, but that was long ago."
- "I saw Sev Sallow at Foundation, but that was days ago, you know."
  -> [track] Head to Foundation (node 5)
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Oro Torholm (he/him, labourer), trade
Intent: Say you'll tell the hunter where Sev Sallow went if he brings your level some medicine. Don't give the place yet.

- "I know where Sev Sallow went if you bring some medicine to my level."
- "You want medicine? I’ll tell you where Sev Sallow is—but only if you bring it."
  -> [fetch] Bring medicine (node 3)
  -> [question] Ask someone else (node 4)

### Node 3: search, witness Oro Torholm (he/him, labourer), tells
Intent: The hunter brought the medicine. Keep your word: tell him Sev Sallow went to Foundation.

- (template: no generated line passed)
  -> [track] Head to Foundation (node 5)

### Node 4: search, witness Wren Wickford (she/her, labourer), refuses
Intent: Refuse to tell the hunter anything about Sev Sallow. Make it clear why: Sev Sallow is one of yours.

- "Sev Sallow is a friend. Don't ask me about him, hunter."
- "Sev Sallow is one of mine. You don't get that kind of info."
  -> [question] Ask someone else (node 5)

### Node 5: confront, mark Sev Sallow (she/her, grower), runs
Intent: Panic and run: a shout, no threats, no explanations.

- "They'll come for the marker first."
- "Shift. The Ledger's on the board."
  -> [track] Give chase (node 6)

### Node 6: confront, mark Sev Sallow (she/her, grower), defiant
Intent: Stand your ground and spit one bitter line at the hunter. No threats you can't back.

- "You think you're the dog? I've seen worse in the purifier."
- "They want me for theft. I didn't have a choice."
  -> [capture] Bring them in alive (node 8)
  -> [kill] Kill them (node 13)
  -> [question] Hear them out (node 7)

### Node 7: confront, mark Sev Sallow (she/her, grower), offers
Intent: Offer the hunter ₡213 to let you go. Make it sound like everything you have.

- "₡213, hunter. I’ve got nothing but that."
- "₡213, take it. The Ledger’s not going to care."
  -> [take_bribe] Take the money (node 9)
  -> [refuse] No deal (node 6)

### Node 8: resolution, mark Sev Sallow (she/her, grower), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "The Ledger's mark is on me. I'm done with this."
- "You'll find me where the rations are low."
  -> [leave] Hand them to the Ledger (node 14)

### Node 9: resolution, mark Sev Sallow (she/her, grower), relieved
Intent: The hunter took your money and let you go. Thank him or warn him as you slip away.

- "I paid and I'm free. You never saw me."
- "You took what was mine. I'll be back, Ren."
  -> [leave] Let them go (node 12)

### Node 10: aftermath, requester Yara Oster (she/her, chemist), satisfied
Intent: React to Sev Sallow being brought in alive: relief or grim satisfaction.

- "You got Sev Sallow? I didn’t ask for this."
- "I put the contract on Sev Sallow. Let the Ledger take it."
  -> [leave] Leave (ends)

### Node 11: aftermath, requester Yara Oster (she/her, chemist), cold
Intent: Sev Sallow is dead. Show cold approval.

- "I put the contract on Sev Sallow. That’s what I did."
- "The contract was on Sev Sallow. I didn’t say no."
  -> [leave] Leave (ends)

### Node 12: aftermath, requester Yara Oster (she/her, chemist), furious
Intent: You found out the hunter let Sev Sallow walk for money. Be angry.

- "I put the contract on Sev Sallow. You let him go for money?"
- "You took a job for the Ledger. Now you let Sev Sallow walk?"
  -> [leave] Leave (ends)

### Node 13: aftermath, kin Wren Wickford (she/her, labourer), vengeful
Intent: The hunter killed Sev Sallow. Make him feel it, and say what Sev Sallow was to you.

- "This is for Sev Sallow, Vale. You took a life for a mark."
  -> [leave] Walk on (node 11)

### Node 14: aftermath, kin Wren Wickford (she/her, labourer), grieving
Intent: The hunter took Sev Sallow to the Ledger. Curse him or beg for Sev Sallow.

- "Sev Sallow is my friend, but you took them to the Ledger?!"
- "I don’t care about the Ledger, Sev Sallow is mine."
  -> [leave] Walk on (node 10)


## Crowd barks

**Vos Ostholm** (he/him, water tech, The Undertrack; shaken by something recent)

- bark.idle: (template)
- bark.spots_ren: "Shift heavy. Don't let the board see you."
- bark.spots_ren: "Marker in the dirt. Not today."
- bark.recognises_ren: "You heard he brought Wren Ivelton in alive. That's not a mistake."
**Lio Pryvale** (he/him, grower, The Undertrack; getting by)

- bark.idle: "Purifier's broken. Can't trust it anymore."
- bark.idle: "Rations got thin. Ledger's not asking for more."
- bark.spots_ren: "Water's too heavy. Can't lift the board."
- bark.spots_ren: "Mark's shift's over. Don't look at the hunter."
- bark.recognises_ren: "I heard he brought Wren Ivelton in alive. Still fresh."
- bark.recognises_ren: "That's the one. Still got the mark."
**Fen Lomer** (he/him, labourer, The Undertrack; behind on Ledger payments)

- bark.idle: (template)
- bark.spots_ren: "Shift's done. Don't let that mark slip."
- bark.spots_ren: "Water's tight. That board's got a price."
- bark.recognises_ren: "You heard he brought Wren Ivelton in alive. Don't make me remind you."
- bark.recognises_ren: "I heard he brought Wren Ivelton in alive. You're not forgotten."
**Nadia Narvale** (she/her, hunter, Foundation; getting by)

- bark.idle: "Purifier's out. Need to find a new one before the shift ends."
- bark.idle: "Rations got skinnier. I'll have to check the board again."
- bark.spots_ren: "Hunter. Somebody's night just got worse. Stay sharp."
- bark.recognises_ren: "You heard he killed Ulla Veyden? Stay clear, Ren."
- bark.recognises_ren: "That's the one with the price. Don't get close."
**Dara Dunwell** (she/her, labourer, The Undertrack; getting by)

- bark.idle: "Water's still too heavy to lift. I'll need a break."
- bark.idle: "Shift's done and I'm still hungry. Maybe the board's wrong."
- bark.spots_ren: "Water's too cheap. Not for you."
- bark.spots_ren: "Shift's over. You're not here."
- bark.recognises_ren: "He let Emre Eskric go for a bribe. You don't want that."
- bark.recognises_ren: "That's why you're here, Ren. Stay away."
**Zed Ivelby** (he/him, labourer, The Undertrack; getting by)

- bark.idle: (template)
- bark.spots_ren: "Keep moving. That mark's got a ledger."
- bark.spots_ren: "Don't look. The board's got your name."
- bark.recognises_ren: "You saw him with Wren Ivelton? Better keep your eyes open."
- bark.recognises_ren: "I heard he brought Wren Ivelton in alive. Stay out of this."
