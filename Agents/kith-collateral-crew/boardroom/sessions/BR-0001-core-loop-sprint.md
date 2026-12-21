# BR-0001 · Core gameplay loop sprint
Kind: sprint · Opened: 20 Dec 2026 · Milestone: M1 (Vertical slice) · Status: OPEN

## Agenda
Isaac: "This is a sprint planning meeting. We need to plan a core gameplay loop to be able to test, and we need to assess the game state. The rough space we're testing this loop in is nearly created, but not yet; this is why we are planning the sprint. We have a player with a gun that aims and shoots, they crouch, they sprint, they jump, and interact with ships/cars and can fly, and a prototype city to explore. We need to add mantling, climbing, a jet pack of some kind with a helmet, the core mechanics for hunting, a shop system. We should design 3 hunts that explore the majority of the gameplay loop."

Asks of each seat:
1. Assess the game state for your department (built, half-built, missing for the loop).
2. Your department's work for: mantling, climbing, jet pack + helmet, core hunt mechanics, shop system.
3. Design (lead) proposes the 3 hunts; Tech and Art say what each one needs. Together the 3 should cover Brief → Locate → Identify → Chase → Capture → Deliver → pay/shop.
4. What can wait until after this sprint.

## Context (Producer's state assessment, 20 Dec 2026)
**Built (C++ in `Source/KithCollateral/KC/`, with automation tests in `KC/Tests/`):**
- `KCRevolverComponent`: six-round revolver, camera-aimed hitscan, damage + physics push, reload (tests).
- `KCManeuverComponent`: hold-to-sprint, crouch toggle, board a nearby ship; owns walk speed incl. aim slow-down. Inputs built at runtime (`shortcut:` note: move to input assets later) (tests).
- `KCShipPawn`: pilotable ship with limited boost; vehicle shell tests.
- `KCCityBlockout` + `KCCityStreamer`: prototype city: blockout street grid, streamed procedural tiles, Voronoi district zoning (core, residential, slum, market, industrial, data centre, park, arena) (tests).
- `KCTrafficDirector`: ambient air traffic on looping routes (tests).
- `KCAnimVars`: pushes gameplay state into anim BPs. Twinblast retargeted from Manny.
- Maps: `Content/Maps/L_Proto`, `L_Proto_01`. Many third-party kits in `Content/` (see N8 / licence audit).

**Not built (from the agenda and GDD "The hunt", "Movement", "Bounty board"):** mantle, climb/ledge hang, jump pack, helmet/visor (scan, mark tag), bounty board, marks + decoys + crowd, chase/escape AI, capture (snare/tackle), lockup delivery, credits/debt HUD, shop.

**Process gaps the board should know about:**
- `STATUS.md` still says M0 "planned, awaiting go" and `orders/M0.md` tickets were never run through the crew; the 25 commits above were made directly. M0's Done-when (traversal via Game Animation Sample, `KC.Dump`, decision ledger, ASSETS.md licences) is mostly unmet or unverified.
- `gdd/GDD_Producer.md` "M1 and later": plan nothing beyond M0 until M0 is GO. This session asks Isaac to waive or re-scope that.
- Open Needs touching this sprint: N7 (plugins for motion matching / mantle — Tier 3), N8 (Foundation kit), N1/N2 (hover bike).

**GDD references:** `gdd/MASTER_GDD.md` sections "Player fantasy and core loop", "The hunt", "Movement, stealth, combat and the hover bike" (jump pack, grapple, visor), "Bounty board, debt and economy"; `gdd/GDD_Producer.md` M1 row (one street bounty end to end).
Note: the GDD's "jump pack" (short boost, slowed fall, 2 bursts) and "visor" are the agenda's jet pack and helmet.

## Round 1 · positions
### tech
### design
### art
### planner

## Round 2 · responses (only if a seat replied OBJECT)

## Producer summary

## Resolution (Isaac)
