# Kith & Collateral — Game Design Document

Dec 16, 2026 · @Isaac Thompson

## Overview

Kith & Collateral is a single-player, third-person bounty-hunting game in a realistic sci-fi setting, built in Unreal Engine 5.8 for PC. You start at the bottom of a vertical city on the planet Mirethe and hunt your way up to buy back the contract your father sold you into. Clearing the debt wins you a ship and a way off-world.

**Logline.** Your father taught you to steal, then sold you to the bounty hunters to save his own life. Climb the city, pay off the debt and take a ship off-world after him.

**Title.** Kith & Collateral, chosen 17 Dec 2026 (earlier working title Neon Bond; the RUN prototype is titled *Debt in Neon Shadows*).

**Pillars**

1. **Read the crowd.** Every hunt starts with finding the mark. You use descriptions, scans and behaviour to pick one person out of a living crowd, and decoys punish guessing.
2. **The chase is the set piece.** Captures end in pursuits across streets, rooftops, tunnels and freight lanes, on foot or on a hover bike.
3. **Case it or crash it.** High-value marks hide inside other syndicates. You can scout and ghost them out with the thief’s craft your father taught you, or go in loud.
4. **Climb to get out.** You start at the lawless bottom of the city. Each tranche of the debt you pay opens the next level up, and the last one opens the skyport and your ship.

**Scope.** Planet 1 (Mirethe) is the first release, about 8–10 hours for the ₡60,000 debt plus repeatable contracts. Later planets reached by ship come after release. The game is built with the Sand & Deliver studio kit (leads, contracts, gates, milestones) in its own git repo and Linear project.

## Inspirations

Kith & Collateral borrows mechanic shapes and visual references from five sources and nothing else: no names, lore, characters, ships, art or music from any of them. All characters, factions, planets and places here are original.

| Source | What we take | What we leave |
| --- | --- | --- |
| RUN prototype (*Debt in Neon Shadows*) | The debt hook, the bounty board, identify-by-description, decoys that bolt, scan then tackle, escape doors, gear tiers | Portrait phone camera, blocky placeholder art, flat economy |
| Bounty-hunter games of the early 2000s | Scanning bystanders for hidden secondary bounties, a grapple-and-bind capture tool, a short-burst jump pack | Licensed universe, shooter-first level design |
| *Prey 2* (cancelled, 2014 reveal) | An open alien-noir city hub, picking a mark out of a crowd, capture paying more than a kill, marks who bargain, fast rooftop traversal | Its setting, species, protagonist and story |
| *Star Wars 1313* (cancelled) | A stacked underworld where each level has its own tone, cinematic traversal set pieces, a mature and grounded mood | Its setting, characters and franchise elements |
| *Star Wars: Knights of the Old Republic* | An opening planet whose city is layered from rich upper towers down through an under-city to a lawless bottom, used as the **visual reference** for Mirethe’s levels. Also leaving the first planet on a ship you acquire, then travelling between planets | Its setting, story, characters and ships. We also reverse the direction: you start at the bottom and climb |

The combination is ours: crowd-reading investigation feeding a traversal chase, framed by a personal debt, in a city you climb to earn a ship off-world.

## Player fantasy and core loop

You are the best tracker in a city that owns you. The fantasy is picking one face out of a thousand, then outrunning them across a city that wants them to get away.

*Diagram: Identifying the mark sets up the chase, and the chase sets the pay (core loop · one bounty, 7 steps)*

One bounty takes about 8–15 minutes. Identify is the step that makes Kith & Collateral different, and an escape still feeds the loop: the fee comes out of your credits and the mark returns harder.

## The hunt

Every bounty runs through six phases. Investigation decides how hard the chase is, and the chase decides how much the bounty pays.

1. **Brief.** The board gives a name, an offence, a district and two or three description fragments (coat colour, headgear, gait, an implant, a companion). The payout is quoted alive and dead.
2. **Locate.** A search zone appears on the map. You narrow it with clues: question a witness, inspect a dropped item, read a ledger or follow a trail of scanned contacts.
3. **Identify.** The visor scans a person you keep in view for a short hold, about 1.5 s. A decoy scan costs time and raises the mark’s alert. Scanning never makes a decoy run; only getting too close does.
4. **Chase.** The verified mark is tagged. They pick a route away from you towards one of the district’s escape points, using crowds, traffic, rails and drops. Losing line of sight starts a search timer.
5. **Capture.** You bind them (snare, grapple line), tackle them, or take them down non-lethally. Some marks stop and bargain, offering money, a lead on another mark or a way into a sealed area.
6. **Deliver.** You walk or ride the mark to a Syndicate lockup or a drop drone. Rival hunters and the mark’s crew can intercept on the way.

**Failure.** The mark escapes by reaching an escape point. You pay an escape fee scaled to the bounty, and the mark’s file moves to a harder tier with a new look.

**Fairness rules** (fixing the prototype)

- The true mark always shows one tell when they bolt: a glance back plus the HUD tag pulsing. Decoys never head for an escape point.
- A dodged snare or tackle is announced: the mark flashes, and the HUD shows *Evaded*.
- Description fragments use shape as well as colour (silhouette, hat, gait, glow pattern), so they stay readable for colour-blind players.

**Hidden warrants.** At any time you can sweep a crowd with the visor and flag low-value marks hiding in it. They are small, quick money between main bounties.

### Organisation contracts

Most bounties are cheap street marks: lots of them, quick, and plentiful at the bottom of the city. A few on every level are high-value marks protected by another syndicate. They pay 5–10 times a street bounty and are played as infiltration missions, not crowd hunts.

| Organisation | Territory | Typical mark |
| --- | --- | --- |
| Ashgate Cartel | Foundation, The Undertrack: fight pits, chem labs | A pit boss, a chemist, a debt collector |
| The Quiet Hand | Every level, hidden: safehouses, fences | A thief or smuggler. Ren’s father’s syndicate, so these are personal |
| Freightline Union | Freightline Docks: depots, cranes, customs | A quartermaster, a crooked inspector |
| Meridian Holdings | Halo Row, Glasswater Exchange: offices, vaults | An executive, a security chief |

**Three approaches** (mix them freely)

1. **Case it.** Scout first: tag guards with the visor, learn patrol loops and shift changes, find vents, roof access and service doors, lift a keycard or overhear a password.
2. **Ghost it.** Get in, take the mark and get out unseen, using shadows, locks, pickpockets and silent takedowns. It pays a +30% bonus and leaves your Standing with that organisation intact.
3. **Go loud.** Fight through the crew. It’s faster to start, but the mark runs for a vehicle or a panic room, Heat spikes, and the organisation turns hostile on that level until you pay it off or lie low.

Being spotted while ghosting doesn’t fail the contract. It turns it loud.

## Movement, stealth, combat and the hover bike

Ren has three ways through any problem: outrun it, sneak past it or fight it. Every approach is valid, and each pays out differently.

**Movement.** Motion-matched locomotion from the Game Animation Sample: walk, jog, sprint, slide, vault, mantle, hurdle, ledge hang and drop. Crowds part around a sprinting hunter but slow them down.

**Gadget traversal**

| Gadget | What it does | Limit |
| --- | --- | --- |
| Jump pack | A short boost up or across a gap, and a slowed fall | Fuel recharges on the ground, 2 bursts at tier 1 |
| Grapple line | Pulls you to marked anchor points (signs, cranes, railings) | Anchors only, with a cooldown |
| Visor | Scan, clue highlights, mark tag, last-seen ghost, guard tags | Scanning needs line of sight |

**Stealth: the Hand’s craft.** Teodor trained Ren in the Quiet Hand’s thief skills, and those skills are the stealth kit:

- Crouch-walk, cling to shadows (light and noise both count), and hide in crowds and alcoves.
- Lockpick and bypass doors, safes and cuffs; pickpocket keycards, credits and evidence.
- Silent takedowns, either non-lethal (choke, stun) or lethal (blade). Carry and hide bodies.
- Distract with thrown objects or a hacked light or speaker.

**Combat.** Lethal and non-lethal are both first-class choices.

- **Non-lethal:** stun baton, snare launcher (binds a verified mark), shock pistol.
- **Lethal:** blaster sidearm, rifle (found or bought), blade takedowns. A dead mark pays 50%, and kills raise Heat faster than stuns.
- **Enemies:** the mark’s crew, organisation guards, rival hunters and city Enforcers (upper levels).
- **Cover:** light, contextual cover. Fights are short and break the chase rather than replace it.

**Heat.** Civilian harm, gunfire, bodies found and property damage raise Heat. At high Heat, Enforcers or the local organisation lock down the streets, and the mark gets an easier escape.

**Hover bike.** Ren gets a hover bike early in Freightline Docks, or earlier through a bounty. It carries you along the long levels (freight lanes, transit tunnels, ring roads) and is used in bike chases when marks flee on their own vehicles. It’s built on the Sand & Deliver bike: the `BP_Bike` setup, camera templates and arm-length tuning.

## Bounty board, debt and economy

The debt is ₡60,000, paid in five tranches. Each tranche paid opens the next level up, and the fifth clears the contract and opens the skyport. Street bounties are cheap and plentiful near the bottom; organisation contracts are where the big money is on every level. All numbers are starting values for the balance pass.

| Level (bottom to top) | Tranche to pay here | Street bounty pay | Organisation contract pay | Paying it opens |
| --- | --- | --- | --- | --- |
| 1 · Foundation | ₡6,000 | ₡150–600 | ₡2,000–3,500 | The Undertrack |
| 2 · The Undertrack | ₡9,000 | ₡400–1,000 | ₡3,000–5,000 | Freightline Docks |
| 3 · Freightline Docks | ₡12,000 | ₡800–1,800 | ₡4,000–7,000 | Halo Row |
| 4 · Halo Row | ₡15,000 | ₡1,200–2,600 | ₡6,000–9,000 | Glasswater Exchange |
| 5 · Glasswater Exchange | ₡18,000 | ₡2,000–4,000 | ₡8,000–12,000 | The skyport and Ren’s ship |

**The board.** On the bottom levels the board is crowded: up to ten cheap street bounties at a time, refreshed often. Each unlocked level also offers one or two organisation contracts, and one story contract per tranche is pinned to the top.

**Money in:** street bounties, organisation contracts, hidden warrants, bargains (a mark buys their freedom), pickpocketed credits and fenced loot, and bonuses for clean work.

**Money out:** gear tiers, snare stock, ammunition, medical, bike upkeep, Heat bribes, escape fees (25% of the quoted pay), and buying peace with a hostile organisation.

**Pay rules:** a dead mark pays 50%. A capture with no Heat adds +15%, and a ghosted organisation contract adds +30%. Letting a mark go for their bribe pays the bribe but costs Ledger Standing.

**Interest.** None for now. The design leaves room to add interest later, for example on a missed tranche, if the climb feels too relaxed.

## World: the city and its districts

Mirethe’s capital is one vertical city: rich towers at the top, an under-city of transit and freight in the middle, and the lawless megastructure roots at the bottom, where Ren starts. Each tranche paid opens the next level up, lifts and transit rides connect them, and every unlocked level stays open for repeat bounties.

*Diagram: You start at the bottom of the city and pay your way up to the skyport (city levels · hub + 5 districts)*

Each level changes one hunting rule, so climbing changes how you play, not only how much you earn:

- **Foundation:** no Enforcers; the Ashgate Cartel and the Hand are the only law. The board is full of cheap marks, and dark, cluttered streets suit stealth.
- **The Undertrack:** dark and thinly populated. Visor range is halved, but marks have nowhere to blend in.
- **Freightline Docks:** long freight lanes for the hover bike, and crews guard marks. Enforcers first appear here.
- **Halo Row:** dense crowds give marks cover and make decoys common.
- **Glasswater Exchange:** Heat rises twice as fast, so ghosting matters most here.

**Beyond Mirethe.** After the skyport, Ren’s ship is the hub. Each later planet is its own self-contained hunting ground with a board, organisations and a story thread following Teodor. Planet count and hooks are still open.

## Story and characters

The story is told through five story contracts, one per tranche. Each follows the trail of the job that ruined Ren’s father, so climbing the city is also working back through why Ren was sold.

**Origin.** Ren Vale grew up inside the Quiet Hand, a thieves’ and smugglers’ syndicate. Their father, Teodor, trained them from childhood in stealth, locks and lifting. Then Teodor ran a job against the wrong client: cargo protected by the Ledger, the bounty syndicate that holds every debt on Mirethe. The Ledger put a price on Teodor’s life. To clear that life debt, he sold the Ledger the one thing worth more than he was: a trained thief, his own child, bonded as a hunter.

**Opening.** Ren wakes in a Ledger lockup at the very bottom of the city, with a bond chip in the neck and a ₡60,000 contract. The Ledger gives them a visor, a snare and a handler, and tells them to hunt. Ren’s stealth skills are the Hand’s craft. Unlocking a technique brings back a memory of Teodor teaching it.

**Cast**

| Character | Role |
| --- | --- |
| Ren Vale | The player (fixed protagonist). Raised a thief, sold as a hunter. Quiet, precise, angry |
| Teodor Vale | Ren’s father, a Quiet Hand smuggler. Sold Ren to save himself, then left Mirethe |
| Dex Harrow | Ren’s Ledger handler, the voice on the visor. Dry, tired, owns their own debt |
| Matron Ossery | Head of the Ledger, in the Glasswater towers. Polite, never raises her voice |
| Sela Quill | Teodor’s old Quiet Hand partner, now a fence at the bottom. Ren’s way back into the Hand |
| Corvin Ash | A rival hunter on the same boards. Sometimes an ally, more often in the way |

**Story contracts** (bottom to top)

1. **Foundation: Brask,** the Hand smuggler who ran the job with Teodor. He names the client whose cargo they stole.
2. **The Undertrack: Tamsin Kell,** the forger who drew up Ren’s bond papers. She shows that Teodor offered Ren himself; nobody forced him.
3. **Freightline Docks: Halvard Crane,** the Freightline Union quartermaster whose cargo it was: a ship’s navigation core. Crane is a full organisation contract.
4. **Halo Row: Auden Pryce,** the Ledger broker who bought Ren. He reveals that Teodor used the navigation core to buy passage off-world.
5. **Glasswater Exchange: the final tranche,** paid to Matron Ossery in person. The Ledger settles the account with a seized ship, the one fitted with the stolen core, and the skyport opens.

**Leaving Mirethe.** With the debt cleared, Ren flies the ship off-world after Teodor. How Ren leaves shapes the next planet:

- **As a Ledger hunter.** Licensed: Ledger boards are open on every planet, and the Hand won’t talk to Ren.
- **With the Hand.** Ren rejoins their father’s syndicate: smuggling jobs and Hand contacts, while the Ledger watches.
- **Alone.** Ren owes no one and has no allies: full pay, no help.

## Progression and gear

Four tracks run side by side: Rank from captures, gear from credits, the Hand’s craft from stealth play, and Standing from your choices. Credits are always split between the debt and your kit, and that split is the core progression decision.

| Track | Earned by | Gives |
| --- | --- | --- |
| Rank (1–10) | XP from captures, more for clean ones | Access to Hard bounties and organisation contracts, gear tiers, sprint stamina |
| Gear tiers (1–3 per item) | Credits at the gear terminal, gated by rank 1 / 4 / 7 | Better visor, jump pack, grapple, snare, baton, sidearm, bike |
| The Hand’s craft (stealth) | Points from ghosted contracts, picked locks, pickpockets, unseen takedowns | Techniques Teodor taught: quieter movement, faster locks, distraction tools, body carry, a memory scene with each |
| Standing (Ledger, Quiet Hand, each organisation) | Delivering or freeing marks, bargains, going loud on an organisation | Ledger: cheaper gear, fee waivers. Hand: fences, tip-offs, safehouses. Organisations: hostile or neutral territory |

**Gear tiers**

| Item | Tier 1 | Tier 2 | Tier 3 |
| --- | --- | --- | --- |
| Visor | 1.5 s scan, 20 m | 1.0 s, 35 m, crowd sweep | 0.6 s, 50 m, through thin walls |
| Jump pack | 2 bursts | 3 bursts, glide | 3 bursts, air dash |
| Grapple line | Anchors, 15 m | 25 m, swing | 30 m, yank a mark off a ledge |
| Snare | Single shot, 1 bind | Wider net | Tracking shot |
| Baton | Stun | Charged stun | Chain stun, 2 targets |
| Sidearm | Blaster, stun setting | Suppressor | Charged shot |
| Hover bike | Base bike | Boost | Armour, tow cable for marks |

Credits, debt, rank, gear, craft and Standing are saved.

## AI

The crowd is both the puzzle and the cover, so the AI has two layers. A cheap mass crowd fills the street, and full actors handle anyone the hunter is dealing with: marks, decoys, crew, rivals and Enforcers.

| Agent | Tech | Behaviour |
| --- | --- | --- |
| Crowd | Mass AI + MetaHuman Crowd Sample | Walks ZoneGraph lanes, parts for a sprinting hunter, scatters at gunfire. Promoted to a full actor when scanned or bumped |
| Traffic | Mass traffic (City Sample) | Lanes and lights, blocks runners, yields to people in its lane |
| Mark | Character + StateTree | Blends in, notices you (sight + hearing), flees to an escape point, hides, bargains when cornered |
| Decoy | Same as mark, decoy flag | Matches part of the description, bolts on close approach, never heads for an escape point |
| Crew | StateTree + EQS | Guards the mark, blocks doors, fights briefly, then breaks off |
| Rival hunter | StateTree | Scans and chases the same mark, and can steal the capture |
| Enforcers | StateTree + EQS | Upper levels only (Docks and up). Spawn with Heat, form roadblocks, and arrest at max Heat (you pay a fine and lose the bounty) |

**Mark perception.** Sight cones with light and cover, from the NPC Eyes Sight System PRO in the library, plus hearing for sprinting, gunfire and the jump pack. Suspicion fills faster when you stare, scan or close in.

**Escape routing.** EQS scores the district’s escape points: away from the hunter, through crowds, over rails the mark can vault. NavMesh links cover vaults, drops and ladders. Escape routes are about three times the straight-line distance, as in the prototype.

**Organisation guards.** These run inside organisation territory and are the law on the lower levels. They have patrol loops, shift changes, vision cones affected by light, and hearing for footsteps, doors and gunfire. Their alert states are *unaware → suspicious → searching → combat*, and a found body or a missing keycard raises the whole site to searching. The same StateTree as crew, plus EQS for search patterns.

## Asset plan from the Fab library

The art direction is realistic sci-fi: City Sample, MetaHumans and Megascans-grade kits, with no stylised packs. About 40 of the 105 Fab library items fit. City Sample, MetaHuman Crowd Sample and Game Animation Sample cover the three hardest problems: a living city, a readable crowd and traversal animation. Every item still goes through the provenance check (licence and source recorded) before import.

| Use | Library items |
| --- | --- |
| City base, crowd and traffic tech | City Sample, MetaHuman Crowd Sample |
| Hunter and mark animation | Game Animation Sample, Free Animation Library, 60 Finger Poses |
| 1 · Foundation (start, megastructure base) | Monolith Megastructure, MEGASTRUCTURE: Fallen City, MEGASTRUCTURE: Alien Modular Sci-Fi World, Abandonned Brutalist Kit, Old Mine, Monolith Sanctuary |
| 2 · The Undertrack (transit and sewers) | Modular Subway Tunnels, Subway Sequencer, Sewers Modular kit, Bunker Kit |
| 3 · Freightline Docks (freight and cranes) | Warehouse, Free sample Warehouse & Storage, Construction Site Vol. 2, Modular Scifi Mechanic Base, Science Fiction Dam City, Water Front Baywalk |
| 4 · Halo Row (market streets) | Cyberpunk City, Synthwave City Kit, Bazaar, Asian Canal Environment |
| 5 · Glasswater Exchange (towers) and the skyport | Science Fiction City, Tropical Science Fiction City, City of Heights Modular Kit, Soul: City, Data Center Modular Kit |
| Organisation interiors | Sci-Fi Brutalist Palace (Ledger, Meridian), Modular Space cantina (Hand fences, bars), Data Center (vaults), Warehouse (Union depots) |
| Ren’s ship | Spaceship Kit Interior/Exterior, Luxury Spaceship Kit |
| Hover bike | Isaac’s hover bike asset (source to confirm), Free Bike Hardsurface Kitbash, Motorcycle Interaction Animset, Sand & Deliver bike code |
| Characters | Dean (MetaHuman preset), Nomad Wave Undercut groom, Tactical Soldier Outfit (guards and Enforcers), MetaHuman Animator markerless plugin (facial capture) |
| Gameplay systems to evaluate | NPC Eyes Sight System PRO (guard and mark sight), Inspection System Pro (clues), Narrative Navigator (map, compass, waypoints), Auto Footsteps Utility (noise), Ability Pack - Time And Space (gadget VFX), FPS Assault Pack (weapons) |

**Not used:** the fantasy, medieval, desert, western, tropical, nature and stylised kits (about 60 items, including Stylized Japanese Street).

**Gaps to source or build:** hunter gadgets (visor, jump pack, grapple), the bond chip, lockpick and bypass tools, Ledger, Hand and organisation branding, holo-ads and signage, and description-fragment clothing variants for the crowd (coats, hats, glow patterns).

## Unreal technical plan

Kith & Collateral is a new UE 5.8 C++ project. Its git repo (with LFS) is at G:/.GAME\_DEV\_/Unreal Projects/Kith\_&\_Collateral, and it has its own Linear project, Kith & Collateral, in team ISA. It reuses the Sand & Deliver studio kit, data pipeline and bike code, so most new work goes into the hunt, stealth and city systems.

**Project shape**

- One C++ game module (`KithCollateral`). Rules live in C++; UI and tuning live in Blueprints and data assets.
- Each level of the city is its own World Partition map, and lifts and transit rides between levels hide the loading. Ren’s ship interior is the hub between planets after Mirethe.
- Content data (bounties, organisation contracts, marks, description fragments, levels, gear, craft techniques, dialogue) lives in JSON, built into DataTables by the existing `build_datatables.py` pattern.

**Systems**

| System | Unreal building blocks | Reuse from PostApocalypse |
| --- | --- | --- |
| Bounty board and contracts | Game-instance subsystem, DataTables | Quest and condition system, DataTable import |
| Debt, rank, Standing, craft, save | Subsystem + `USaveGame` | Save and progression patterns |
| Visor (scan, tag, clues, guard tags) | Actor component, line traces, post-process outline | — |
| Stealth (light, noise, locks, pickpocket, takedowns, bodies) | Light sampling, noise events, AI Perception, interaction component | — |
| Mark, decoy, crew, guard, rival AI | StateTree, EQS, AI Perception, NavMesh links | — |
| Crowd and traffic | Mass AI, ZoneGraph (City Sample), actor promotion on scan | — |
| Hunter movement | Game Animation Sample motion matching and traversal, custom jump pack and grapple | Camera tuning approach |
| Hover bike and bike chases | Hover movement on the bike pawn, chase AI on vehicles | `BP_Bike`, camera templates, mount and dismount |
| Heat, Enforcers, organisation alert | Subsystem + spawn director | — |
| Ship and planet travel (after Mirethe) | Ship interior map as hub, a travel menu to load a planet | — |
| Map screen and waypoints | UMG, Narrative Navigator to evaluate | Map screen zoom and pan |
| Tests | Automation tests, PIE drivers | PIE driver rules, crash-retry tests |

**Performance budget.** City Sample, crowds and realistic lighting are heavy. Set a target PC spec in M0 and profile every level at its gate, not at the end. Sand & Deliver’s late Lumen and texture fixes are the lesson here.

## Milestones and scope

Six milestones take Mirethe from an empty repo to release, run through the studio’s Plan, Run and Gate cycle. M1 is the bet: if one street hunt in the Foundation isn’t fun from board to lockup, nothing after it gets built. Later planets follow release.

*Diagram: A playable hunt in M1 proves the game before the city grows (milestones M0–M5 · one gate each)*

Dates are set once the project name and folder are confirmed and the planner writes `orders/M0.md`.

## Decisions

Isaac locked nine decisions on 17 Dec 2026, and five smaller ones are still open.

| Topic | Decision |
| --- | --- |
| Direction | Start at the bottom of the city and climb. Many cheap bounties below, plus high-value organisation contracts played by stealth or loud |
| Protagonist | Fixed: Ren Vale, raised in a thieves’ syndicate, sold to the Ledger by their father |
| Lethal option | Yes. Lethal and non-lethal are both first-class choices |
| Vehicle | A hover bike, built on the Sand & Deliver bike, using Isaac’s hover bike asset |
| Debt | ₡60,000 in five tranches |
| Interest | Not now; may be added later |
| Art direction | Realistic sci-fi |
| Structure | Planet 1 ends with the debt cleared and a ship; later planets come after. New git repo and Linear project |
| Name and home | Kith & Collateral. Repo at G:/.GAME\_DEV\_/Unreal Projects/Kith\_&\_Collateral, Linear project P-ISA-2 in team ISA |

**Still open**

- [ ] **Hover bike asset.** Which pack or file is it, and what is its licence?
- [ ] **When Ren gets the bike.** Freightline Docks (recommended) or earlier through a bounty?
- [ ] **Number of planets.** How many after Mirethe, and whether each has its own debt-style hook.
- [ ] **Planet and level names.** Mirethe, the Quiet Hand and the other organisations are placeholders until you approve them.
- [ ] **Engine version.** Stay on UE 5.8.3, which the project builds on, until 5.9.1 ships and the key Fab packs support 5.9. Upgrading is a Tier 3 decision.
