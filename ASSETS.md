# Third-party assets

Third-party content is **not in git**. `.gitignore` allowlists `Content/`, so only project-owned folders (`Maps`, our `Input` assets, the maps' external actors/objects) are tracked, and any new pack dropped into `Content/` or `Plugins/` is ignored automatically. Add these to a fresh clone before opening the project, keeping the paths; maps and Blueprints reference them by path.

| Path | Source | How to get it |
|---|---|---|
| `Content/Characters/Mannequins`, `Content/ThirdPerson`, `Content/LevelPrototyping`, template files in `Content/Input` (IA_Jump/Look/MouseLook/Move, IMC_Default, IMC_MouseLook, Touch/) | UE 5.8 Third Person template (Epic) | Content Browser → **Add → Add Feature or Content Pack → Blueprint → Third Person** |
| `Content/Fab/*` (Heavy Tactical Sci-Fi Revolver, M9 Bayonet Tactical Knife, MP9 CAD Model, SKS Rifle High Poly, Tactical Weapon Attachments Starter Pack, Tec-9 Pistol High Poly) | Fab | Search Fab by name → Add to Project |
| `Content/HouseKit` | TODO | TODO |
| `Content/AutoFootsteps`, `Bunker`, `Cyberpunk_City`, `Evil_planet`, `FREE_SciFi_Drone-72e157c6`, `FreeAnimationLibrary`, `JustBStudios`, `MagmaSciFiPistol`, `Megastructure_Fallen_City`, `Megastructure_Scifi_World`, `ModSciInteriors`, `ModSci_EngiProps`, `ModSci_Engineer`, `Modular_Scifi_Mechanic_Base`, `Modular_Sewer_Kit`, `MotoInteractionAnims`, `ParagonTwinblast`, `ROCKY_SAND_PACK`, `Robot_scout_R_21`, `Sci_Fi_city`, `Scifi_Knife`, `Singapore_Canal`, `SoulCity`, `Space_Terminal`, `assassin_pistol`, `kb3d_missiontominerva` | Fab / Epic (TODO: confirm per pack) | Search Fab by pack name → Add to Project |
| `Plugins/MetaHumanCrowdSample_5.8`, `Plugins/Narrativ…`, `Plugins/TitanCli…` | Fab / Epic | Install from Fab into the project |

When a project-owned folder is added under `Content/` or `Plugins/`, give it a `!` rule in `.gitignore`. When a new pack is added, add a row here.
