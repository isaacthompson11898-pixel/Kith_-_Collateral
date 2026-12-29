# Kith & Collateral

Third-person sci-fi bounty-hunting game in Unreal Engine 5.8 (PC). Raised a thief, sold to a bounty syndicate by their father, Ren Vale hunts their way up a vertical city on Mirethe to clear a ₡60,000 debt and win a ship off-world.

- GDD: https://claude.ai/artifact/4ws47yTG9hrrXkNPFti5t7
- Linear: team ISA, project "Kith & Collateral"
- Production: Sand & Deliver studio kit (leads, contracts, gates, milestones), to be copied in at M0.
- Morpheus (emergent world engine that generates the bounty board): `Morpheus/`, plan in `Morpheus/PLAN.md`.

## Where the work is

Every branch from earlier sessions is merged here (Dec 2026).

| Area | Code | Docs and tools |
|---|---|---|
| Morpheus world engine: people, economy, factions, bounty board, voice, stories, wards | `Morpheus/` (headless C++17, own tests) | `Morpheus/PLAN.md`, `VOICE.md`, `STREAMING.md` |
| Wards in Unreal: world sim subsystem, ward volumes, street crowds, promotion | `KC/KCWorldSimSubsystem`, `KCWardVolume`, `KCCrowdAgent`, `KCWardLogic`, `KCMorpheusSources.cpp` | `Docs/WARDS_GREYBOX.md`, `Tools/WardStandIn/run.sh` |
| Foundation streets and buildings: street generator, junctions, facades, interiors | `KC/KCStreetLayout`, `KCGreyboxStreet`, `KCFacade`, `KCBuildingLayout`, `KCBuildingShell` | `Docs/DISTRICT_PROFILES.md`, `Docs/BUILDING_INTERIORS.md`, `Tools/CityData/` |
| City streaming and blockout: tiles around the player, air traffic | `KC/KCCityStreamer`, `KCCityBlockout`, `KCTrafficDirector` | |
| Ship and combat: ship pawn, manoeuvres, revolver, Twinblast retarget | `KC/KCShipPawn`, `KCManeuverComponent`, `KCRevolverComponent` | `Content/KC/` |

Unreal automation tests are in `Source/KithCollateral/KC/Tests/` (`KithCollateral.*`).
