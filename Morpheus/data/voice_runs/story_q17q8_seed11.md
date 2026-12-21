
## Contract 98 (accepted): a story about whether the law is fair to the poor

There is a Ledger contract on Sev Sallow for theft, on Foundation. Theme: justice.

### Node 0 (entry): hook, requester Yara Oster (she/her, chemist), asks
Intent: Ask the hunter to take the contract on Sev Sallow. Your reason is in FACTS; add nothing to it.

- "Sev Sallow robbed me. Find them before they're gone."
- "Sev Sallow is on the run. Let the Ledger take them."
  -> [accept] Take the contract (node 1)
  -> [decline] Not my problem (ends)

### Node 1: search, witness Yara Oster (she/her, chemist), stale
Intent: Tell the hunter Sev Sallow was on Foundation, but that was days ago.

- (template: no generated line passed)
  -> [track] Head to Foundation (node 5)
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Oro Torholm (he/him, labourer), trade
Intent: Say you'll tell the hunter where Sev Sallow went if he brings your level some medicine. Don't give the place yet.

- "Get me medicine and I'll tell you where Sev Sallow went.!"
- "I know where Sev Sallow went. Give me medicine first."
  -> [fetch] Bring medicine (node 3)
  -> [question] Ask someone else (node 4)

### Node 3: search, witness Oro Torholm (he/him, labourer), tells
Intent: The hunter brought the medicine. Keep your word: tell him Sev Sallow went to Foundation.

- "Foundation, I saw Sev Sallow."
- "Foundation, you brought the medicine."
  -> [track] Head to Foundation (node 5)

### Node 4: search, witness Wren Wickford (she/her, labourer), refuses
Intent: Refuse to tell the hunter anything about Sev Sallow. Make it clear why: Sev Sallow is one of yours.

- "Sev Sallow is a friend, but I don't sell out my own. Move on, hunter."
  -> [question] Ask someone else (node 5)

### Node 5: confront, mark Sev Sallow (she/her, grower), runs
Intent: Panic and run: a shout, no threats, no explanations.

- "The board wants my bones first."
- "I'm not a dog, I'm a grower."
  -> [track] Give chase (node 6)

### Node 6: confront, mark Sev Sallow (she/her, grower), defiant
Intent: Stand your ground and spit one bitter line at the hunter. No threats you can't back.

- "I'm not their dog."
- "I'm just a grower on Foundation."
  -> [capture] Bring them in alive (node 8)
  -> [kill] Kill them (node 13)
  -> [question] Hear them out (node 7)

### Node 7: confront, mark Sev Sallow (she/her, grower), offers
Intent: Offer the hunter ₡213 to let you go. Make it sound like everything you have.

- "₡213, mark. The board doesn't care about the lift."
- "₡213, purifier. The water's gone, but the rations are still here."
  -> [take_bribe] Take the money (node 9)
  -> [refuse] No deal (node 6)

### Node 8: resolution, mark Sev Sallow (she/her, grower), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "The board's got me now. No more shifts."
- "I'm marked. They'll come for me next."
  -> [leave] Hand them to the Ledger (node 14)

### Node 9: resolution, mark Sev Sallow (she/her, grower), relieved
Intent: The hunter took your money and let you go. Thank him or warn him as you slip away.

- "You owe me, Vale."
- "The Ledger's got me now."
  -> [leave] Let them go (node 12)

### Node 10: aftermath, requester Yara Oster (she/her, chemist), satisfied
Intent: React to Sev Sallow being brought in alive: relief or grim satisfaction.

- "You're lucky they didn't kill you."
- "The board's got a marker on you."
  -> [leave] Leave (ends)

### Node 11: aftermath, requester Yara Oster (she/her, chemist), cold
Intent: Sev Sallow is dead. Show cold approval.

- "The board owes me Sev Sallow now."
- "I'll take the marker from Sev Sallow."
  -> [leave] Leave (ends)

### Node 12: aftermath, requester Yara Oster (she/her, chemist), furious
Intent: You found out the hunter let Sev Sallow walk for money. Be angry.

- "You let Sev Sallow walk for a bribe?"
- "You took the contract on Sev Sallow—why?"
  -> [leave] Leave (ends)

### Node 13: aftermath, kin Wren Wickford (she/her, labourer), vengeful
Intent: The hunter killed Sev Sallow. Make him feel it, and say what Sev Sallow was to you.

- "Sev Sallow is my friend, and I'll make sure they feel the cost of their theft."
- "The Ledger's board wants Sev Sallow back. I'll take care of it."
  -> [leave] Walk on (node 11)

### Node 14: aftermath, kin Wren Wickford (she/her, labourer), grieving
Intent: The hunter took Sev Sallow to the Ledger. Curse him or beg for Sev Sallow.

- "Sev Sallow is my friend, but the Ledger won't let her go."
- "The board wants Sev Sallow back, and I can't stop it."
  -> [leave] Walk on (node 10)


## Crowd barks

**Vos Ostholm** (he/him, water tech, The Undertrack; shaken by something recent)

- bark.idle: (template)
- bark.spots_ren: "The board's gone dry. I need a lift."
- bark.spots_ren: "Water's scarce. Shifts are tight."
- bark.recognises_ren: "The board wants him back. They'll pay."
- bark.recognises_ren: "He's climbing the levels. I'm watching."
**Lio Pryvale** (he/him, grower, The Undertrack; getting by)

- bark.idle: "Purifier's out. Need to find another way to clean."
- bark.idle: "Rations are low. I'll see if the board can help."
- bark.spots_ren: "Water's low. Rations are thin."
- bark.spots_ren: "The board's tight. Marker's gone."
- bark.recognises_ren: "I saw him come, the board's eyes on me."
- bark.recognises_ren: "He brought Wren Ivelton in alive, but I'm not done yet."
**Fen Lomer** (he/him, labourer, The Undertrack; behind on Ledger payments)

- bark.idle: (template)
- bark.spots_ren: "Ledger's leash is loose. Don't let it get loose."
- bark.spots_ren: "Shift left. Rations are thinning."
- bark.recognises_ren: "I'm nobody, Wren Ivelton. Keep walking."
- bark.recognises_ren: "The board's got a marker for you."
**Nadia Narvale** (she/her, hunter, Foundation; getting by)

- bark.idle: (template)
- bark.spots_ren: "Marker on the board. Need a lift."
- bark.spots_ren: "Water's low. Rations are thin."
- bark.recognises_ren: "The board wants him out of sight."
- bark.recognises_ren: "He's climbing the levels, I see."
**Dara Dunwell** (she/her, labourer, The Undertrack; getting by)

- bark.idle: (template)
- bark.spots_ren: "Water's a marker now. Keep the lift up."
- bark.spots_ren: "Rations are tight. Shifts are long."
- bark.recognises_ren: "Vale. I heard he let Emre Eskric go for a bribe."
- bark.recognises_ren: "He's climbing, Vale. Let him pass."
**Zed Ivelby** (he/him, labourer, The Undertrack; getting by)

- bark.idle: (template)
- bark.spots_ren: "Marker on the board, no lift today."
- bark.spots_ren: "Water rationed, shift late."
- bark.recognises_ren: "The board's got a price on Wren Ivelton."
- bark.recognises_ren: "I'm nobody, Wren Ivelton. Keep walking."
