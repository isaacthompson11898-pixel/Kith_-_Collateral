# Third-party assets

Third-party content is **not in git**. `.gitignore` allowlists `Content/`, so only project-owned folders (`Maps`, `KC`, our `Input` assets, the maps' external actors/objects) are tracked, and any new pack dropped into `Content/` or `Plugins/` is ignored automatically. Add these to a fresh clone before opening the project, keeping the paths; maps and Blueprints reference them by path.

| Path | Source | How to get it |
|---|---|---|
| `Content/Characters/Mannequins`, `Content/ThirdPerson`, `Content/LevelPrototyping`, template files in `Content/Input` (IA_Jump/Look/MouseLook/Move, IMC_Default, IMC_MouseLook, Touch/) | UE 5.8 Third Person template (Epic) | Content Browser → **Add → Add Feature or Content Pack → Blueprint → Third Person** |
| `Content/Fab/*` (Heavy Tactical Sci-Fi Revolver, M9 Bayonet Tactical Knife, MP9 CAD Model, SKS Rifle High Poly, Tactical Weapon Attachments Starter Pack, Tec-9 Pistol High Poly) | Fab | Search Fab by name → Add to Project |
| `Content/HouseKit` | TODO | TODO |
| `Content/AutoFootsteps`, `Bunker`, `Cyberpunk_City`, `Evil_planet`, `FREE_SciFi_Drone-72e157c6`, `FreeAnimationLibrary`, `JustBStudios`, `MagmaSciFiPistol`, `Megastructure_Fallen_City`, `Megastructure_Scifi_World`, `ModSciInteriors`, `ModSci_EngiProps`, `ModSci_Engineer`, `Modular_Scifi_Mechanic_Base`, `Modular_Sewer_Kit`, `MotoInteractionAnims`, `ParagonTwinblast`, `ROCKY_SAND_PACK`, `Robot_scout_R_21`, `Sci_Fi_city`, `Scifi_Knife`, `Singapore_Canal`, `SoulCity`, `Space_Terminal`, `assassin_pistol`, `kb3d_missiontominerva` | Fab / Epic (TODO: confirm per pack) | Search Fab by pack name → Add to Project |
| `Plugins/MetaHumanCrowdSample_5.8`, `Plugins/Narrativ…`, `Plugins/TitanCli…` | Fab / Epic | Install from Fab into the project |

When a project-owned folder is added under `Content/` or `Plugins/`, give it a `!` rule in `.gitignore`. When a new pack is added, add a row here.

## City packs added locally, 2026-12-20

These folders contain assets on this workstation. Use the canonical roots below: `Content/Data_Center` becomes `/Game/Data_Center` in Unreal. Some downloads also remain inside `Content/<pack name>-<id>/Content/`; those are download copies, not the paths to use for new city references. Keep the canonical roots when restoring the project on another machine. Pack names below come from local download folders where available; listing details are still to be recorded for folders without one.

The first integration pass targets **industrial and data-centre districts**. Modular walls, floors, and props need assembling at their intended scale before use as whole buildings in the city streamer.

| Canonical folder under `Content/` | Local pack name / identifier | Intended city use |
|---|---|---|
| `Data_Center` | Data Center Modular Kit - Exterior / Interior (`cc31d59e`) | Data halls, cooling plant, server rooms and service yards |
| `Scene_Warehouse` | Industrial Warehouse (listing to record) | Warehouse structures, loading areas and industrial props |
| `Warehouse_Storage` | Listing to record | Storage and warehouse dressing |
| `Construction_VOL1`, `Construction_VOL2` | Listing to record | Construction sites, freight containers and materials |
| `Abandonned_Brutalist` | Abandonned Brutalist Kit (`d7eaa1d4`) | Concrete service buildings and neglected industrial edges |
| `Citadel` | Listing to record | Large structural pieces and landmarks |
| `City_of_height` | Listing to record | Arches, bridges and terrace structure |
| `Monolith_megastructure` | Listing to record | Industrial infrastructure, generators and megastructure details |
| `Dam_city` | Science Fiction Dam City (`4915a07f`) | Heavy infrastructure and outer industrial districts |
| `ModularSubwayTunnels` | Listing to record | Underground transit and maintenance corridors |
| `Scene_Bazaar_Vol1` | Historic Bazaar Vol 1 (listing to record) | Market stalls, shopfronts and undercity dressing |
| `Waterfront_Baywalk` | Listing to record | Waterfront circulation and public spaces |
| `Gas_Station` | Gas Station - Road 66 - Exterior/Interior (`4a3fc311`) | Outer-city service facilities |
| `Alien_Biomass` | ALIEN BIOMASS - Modular Research Facility (`881db68e`) | Research and industrial interiors |
| `Asteroid_base` | Asteroid Base kit (`43772f4e`) | Utility structures and port details |
| `Ice_Station` | Sci-Fi Snow station modular Pack (`e161980e`) | Select industrial modules; review snow treatment before reuse |
| `Mountain_base` | Mountain Base (`9e2e67bd`) | Outer-city utility compounds |
| `Red_Echo` | Alien Desert Station (`22e6a6da`) | Select service-station and industrial modules |
| `Sci_FI_Valley_Village` | Science Fiction Valley Town (`2e7272b6`) | Outskirts settlements |
| `Sci_Fi_Grassland` | Sci-Fi Grassland (`22cb1610`) | Outer-city landscape and infrastructure |
| `Space_cantina` | Modular Space cantina - Exterior / Interior (`04ce6ef7`) | Hospitality and market interiors |
| `Spaceship_Kit` | Spaceship Kit Interior/Exterior (`fe85a06e`) | Ship-port and vehicle-related modules |
| `Luxury_spaceship` | Luxury Spaceship Kit - Interior/Exterior (`3d039f0b`) | Selected premium interiors |
| `Alpine_Mountains_Villa` | Alpine Mountains Villa (`83ff9f89`) | Selected residential modules |
| `Martial_art_school` | Martial Art Training School (`3dec439d`) | Neighbourhood training spaces |
| `Jibokjae` | KHS - Jibokjae House Complex, Gyeongbokgung Palace (`5366c94d`) | Heritage landmarks and courtyards |
| `Jongmyo` | KHS - Korean Jongmyo Shrine (`48e1bf4a`) | Heritage landmarks |
| `Nakseonjae` | KHS - Nakseonjae, Changdeokgung Palace (`ef58f7ec`) | Heritage neighbourhoods and courtyards |
| `SeonwonjeonObject` | KHS - Seonwonjeon Ritual Objects Pack (`470bc4fe`) | Interior dressing for suitable heritage spaces |
| `SojubangComplex` | KHS - Sojubang, Gyeongbokgung Palace (`3ebdd91e`) | Heritage service buildings |
| `UnhyeongungCollection` | KHS - UnhyeongungCollect (`f6026f6c`) | Heritage architecture and objects |
| `Yeonkyung` | KHS - Yeonkyungdang (`c1bae257`) | Heritage architecture |
| `StylizedBridge` | Ready Map Vol 2 - Bridge Environment / Nature (`95ff3c25`) | Reference or reserve; review against the city's realistic art direction |

### First pass in `L_Proto_01`

The `KC_CityStreamer` district profiles use these packs for service yards:

| District | Requested yard width | Meshes |
|---|---|---|
| Industrial | 18 m | `Construction_VOL1/Meshes/SM_FreightContainer_01`, `Construction_VOL1/Meshes/SM_CinderStack_Pallete_01a`, `Scene_Warehouse/Assets/MS/3D/Ind_Aba_Box_Dusty_Metal_Pristine_01/SM_Ind_Aba_Box_Dusty_Metal_Pristine_01` |
| DataCenter | 12 m | `Data_Center/Meshes/Chiller/SM_chiller_01` through `SM_chiller_04` |

Yards reserve at most 30% of a plot's depth along its +Y edge. Equipment uses native dimensions, leaves a 4 m lane next to the building, and stays inside the plot with 1 m edge margins and 2 m gaps between pieces. Each yard has at most 16 instances. Through-towers retain their full building plots. Set a profile's `ServiceYardWidth` to zero to disable its yards. This pass adds exterior equipment; modular data halls and warehouse interiors remain to be assembled.
