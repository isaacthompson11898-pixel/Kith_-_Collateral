
## Contract 98 (accepted): a story about who profits when others go without

There is a Ledger contract on Sev Sallow for theft. Theme: greed.

### Node 0 (entry): search, witness Oro Torholm (he/him, labourer), stale
Intent: Tell the hunter Sev Sallow was on Foundation, but that was days ago.

- "Foundation was a place, but that was days back. Sev Sallow was there."
- "Days ago, Sev Sallow was on Foundation. You’ll find her there."
  -> [track] Head to Foundation (node 3)
  -> [question] Ask someone else (node 1)

### Node 1: search, witness Wren Wickford (she/her, labourer), refuses
Intent: Refuse to tell the hunter anything about Sev Sallow, and make it clear you protect Sev Sallow.

- "Sev Sallow is a friend. You don’t want to talk to her."
- "Sev Sallow is a friend. You’ll find nothing here."
  -> [question] Ask someone else (node 2)

### Node 2: search, witness Rhea Morne (he/him, labourer), stale
Intent: Tell the hunter Sev Sallow was on Foundation, but that was days ago.

- "Foundation was a bad place, but Sev Sallow was there days back."
- "I saw Sev Sallow at Foundation, but that was days ago."
  -> [track] Head to Foundation (node 3)
  -> [leave] Drop it for now (ends)

### Node 3: confront, mark Sev Sallow (she/her, grower), runs
Intent: Panic and run: a shout, no threats, no explanations.

- (authored) "No. Not me. Not today!"
- (authored) "Hunter! Move!"
  -> [track] Give chase (node 4)

### Node 4: confront, mark Sev Sallow (she/her, grower), defiant
Intent: Stand your ground and spit one bitter line at the hunter. No threats you can't back.

- "You took what you could. Now you're paying for it."
- "They want me for theft. You're not the one who's lost."
  -> [capture] Bring them in alive (node 6)
  -> [kill] Kill them (node 11)
  -> [question] Hear them out (node 5)

### Node 5: confront, mark Sev Sallow (she/her, grower), offers
Intent: Offer the hunter ₡213 to let you go. Make it sound like everything you have.

- "₡213, you’ve got what it takes. I’m done with this place."
- "₡213, I’ll give you everything. Just don’t let the Ledger find me."
  -> [take_bribe] Take the money (node 7)
  -> [capture] No deal: Bring them in alive (node 6)
  -> [kill] No deal: Kill them (node 11)

### Node 6: resolution, mark Sev Sallow (she/her, grower), resigned
Intent: The hunter is walking you to the lift. One last word: resigned or bitter.

- (template, nothing passed) "Fine. Walk me to the lift."
  -> [leave] Hand them to the Ledger (node 12)

### Node 7: resolution, mark Sev Sallow (she/her, grower), relieved
Intent: You paid and the hunter is letting you go. Slip away with one line: thanks, or a warning to keep quiet.

- "Thanks, but you'll never walk free from this place."
- "You think you're done? The Ledger doesn't forget."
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

- "Sev Sallow was my friend, Ren. You took her for nothing."
- "Sev Sallow never asked for this. You took her for nothing."
  -> [leave] Walk on (node 9)

### Node 12: aftermath, kin Wren Wickford (she/her, labourer), grieving
Intent: The hunter took Sev Sallow to the Ledger. Curse him or beg for Sev Sallow.

- "Sev Sallow is my friend, but you took her to the Ledger?!"
- "I told you to leave Sev Sallow alone, but you didn’t."
  -> [leave] Walk on (node 8)


## Crowd barks

**Nadia Narvale** (she/her, hunter, Foundation; getting by)

- bark.idle: (template)
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You didn't kill Ulla Veyden, Vale. Stay where you are."
- bark.recognises_ren: "I saw you take down Ulla Veyden. Don't move."
**Volk Sallley** (they/them, water tech, Foundation; getting by)

- bark.idle: "Water's still too tight. I'll take the shift."
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You let Ilse Torton go for a bribe? That's not how it works."
- bark.recognises_ren: "I heard you let Ilse Torton go. You better explain."
**Jun Dunden** (she/her, grower, Foundation; getting by)

- bark.idle: "Stock's gone. Someone's got to be eating it while we starve."
- bark.idle: "Rations thin. Someone's still getting theirs. Who?"
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You're not the first to bring Volk Veyow in. Watch your back."
- bark.recognises_ren: "I didn’t expect to see you here. You’re not supposed to be alive."
**Wren Sallby** (she/her, labourer, Foundation; getting by)

- bark.idle: (template)
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You heard me kill Ulla Veyden? Better not."
- bark.recognises_ren: "I don’t need no trouble, Ren. Keep moving."
**Vos Ostholm** (he/him, water tech, The Undertrack; shaken by something recent)

- bark.idle: "The water's still too thin. I'll have to ration it harder."
- bark.idle: "Shift's done and I'm still hungry. No one's fixed the pipes."
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You didn't forget, did you? Wren Ivelton was worth the climb."
- bark.recognises_ren: "I saw you bring Wren Ivelton in. That's not something you do lightly."
**Lio Pryvale** (he/him, grower, The Undertrack; getting by)

- bark.idle: (template)
- bark.spots_ren: (authored) "Hunter. Eyes down."
- bark.spots_ren: (authored) "Ledger's dog. Keep walking."
- bark.recognises_ren: "You heard me bring Wren Ivelton in alive. That's not a mistake."
- bark.recognises_ren: "You think I'm forgetful? Wren Ivelton was in your hands."
