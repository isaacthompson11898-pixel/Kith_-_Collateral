
## Contract 98 (accepted): a story about who profits when others go without

There is a Ledger contract on Sev Sallow for theft. Theme: greed.

### Node 0 (entry): search, witness Oro Torholm (he/him, labourer), stale
Intent: Tell the hunter Sev Sallow was on Foundation, but that was days ago.

- (template, nothing passed) "Sev Sallow was on Foundation, but that was days back."
  -> [track] Head to Foundation (node 3)
  -> [question] Ask someone else (node 1)

### Node 1: search, witness Wren Wickford (she/her, labourer), refuses
Intent: Refuse to tell the hunter anything about Sev Sallow, and make it clear you protect Sev Sallow.

- "Sev Sallow is safe here. Don't let them find you."
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Rhea Morne (he/him, labourer), stale
Intent: Tell the hunter Sev Sallow was on Foundation, but that was days ago.

- (template, nothing passed) "Sev Sallow was on Foundation, but that was days back."
  -> [track] Head to Foundation (node 3)
  -> [leave] Drop it for now (ends)

### Node 3: confront, mark Sev Sallow (she/her, grower), runs
Intent: Panic and run: a shout, no threats, no explanations.

- (authored) "No. Not me. Not today!"
- (authored) "Hunter! Move!"
  -> [track] Give chase (node 4)

### Node 4: confront, mark Sev Sallow (she/her, grower), defiant
Intent: Stand your ground and spit one bitter line at the hunter. No threats you can't back.

- "I'll see them pay for this."
- "The Ledger's got me now."
  -> [capture] Bring them in alive (node 6)
  -> [kill] Kill them (node 11)
  -> [question] Hear them out (node 5)

### Node 5: confront, mark Sev Sallow (she/her, grower), offers
Intent: Offer the hunter ₡213 to let you go. Make it sound like everything you have.

- "₡213, thief. The Ledger never needs to know."
- "₡213, mark. I can pay."
  -> [take_bribe] Take the money (node 7)
  -> [capture] No deal: Bring them in alive (node 6)
  -> [kill] No deal: Kill them (node 11)

### Node 6: resolution, mark Sev Sallow (she/her, grower), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- "The price is right. I'm done."
- "I'm not running. I'm paying."
  -> [leave] Hand them to the Ledger (node 12)

### Node 7: resolution, mark Sev Sallow (she/her, grower), relieved
Intent: You paid and the hunter is letting you go. Slip away with one line: thanks, or a warning to keep quiet.

- "You owe me, Vale."
- "I'm out, you bastard."
  -> [leave] Let them go (node 10)

### Node 8: aftermath, requester Yara Oster (she/her, chemist), satisfied
Intent: React to Sev Sallow being brought in alive: relief or grim satisfaction.

- (authored) "Alive. Good. Let the Ledger have Sev Sallow."
- (authored) "So Sev Sallow answers for it. That's all I wanted."
  -> [leave] Leave (ends)

### Node 9: aftermath, requester Yara Oster (she/her, chemist), cold
Intent: Sev Sallow is dead. Show cold approval.

- (authored) "Sev Sallow's done, then. Good."
- (authored) "That settles it. Don't expect me to mourn."
  -> [leave] Leave (ends)

### Node 10: aftermath, requester Yara Oster (she/her, chemist), furious
Intent: You found out the hunter let Sev Sallow walk for money. Be angry.

- (authored) "You let Sev Sallow walk for money? I won't forget that."
- (authored) "I paid for a hunter, not a bargain."
  -> [leave] Leave (ends)

### Node 11: aftermath, kin Wren Wickford (she/her, labourer), vengeful
Intent: The hunter killed Sev Sallow. Make him feel it, and say what Sev Sallow was to you.

- "Sev Sallow is my friend, but she's gone. You don't remember her?"
- "Sev Sallow was the only one who knew the truth. You don't care about that."
  -> [leave] Walk on (node 9)

### Node 12: aftermath, kin Wren Wickford (she/her, labourer), grieving
Intent: The hunter took Sev Sallow to the Ledger. Curse him or beg for Sev Sallow.

- "Sev Sallow is she/her; 'you' is the listener."
  -> [leave] Walk on (node 8)


## Crowd barks

**Nadia Narvale** (she/her, hunter, Foundation; getting by)

- bark.idle: "Rations are thin, but I'll see you at the market."
- bark.idle: "Water's low, but I'm not thirsty yet."
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You're getting too close, Ren."
- bark.recognises_ren: "Keep moving, you're not safe here."
**Volk Sallley** (they/them, water tech, Foundation; getting by)

- bark.idle: "Water's low, but I'm getting by."
- bark.idle: "Rations are thin, but I'll make do."
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You're getting close, Ren. I heard you let Ilse Torton go for a bribe."
- bark.recognises_ren: "Keep moving, Ren. I'm not worth your time today."
**Jun Dunden** (she/her, grower, Foundation; getting by)

- bark.idle: "The Ledger's greed is making things worse."
- bark.idle: "We'll need to find a way to survive."
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You brought Volk Veyow in alive?"
- bark.recognises_ren: "You brought Volk Veyow in alive."
**Wren Sallby** (she/her, labourer, Foundation; getting by)

- bark.idle: "Rations are dry, but I'll see the river tomorrow."
- bark.idle: "No one's got a hand in the ledger today."
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You're getting close, Vale. I heard you killed Ulla Veyden."
- bark.recognises_ren: "You're not the one who's got a price. I heard you killed Ulla Veyden."
**Vos Ostholm** (he/him, water tech, The Undertrack; shaken by something recent)

- bark.idle: "Water's low, but I'm fine. The Ledger's not here yet."
- bark.idle: "Rations are thin, but I'm still alive. No need to worry."
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You're not the first to forget your deal."
- bark.recognises_ren: "I've seen the cost of betrayal."
**Lio Pryvale** (he/him, grower, The Undertrack; getting by)

- bark.idle: "Rations are tight. I'm still trying to get by."
- bark.idle: "Shift's done, but the hunger's still there."
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You brought Wren Ivelton in alive. I heard you."
- bark.recognises_ren: "I've seen men like you. You're not worth it."
