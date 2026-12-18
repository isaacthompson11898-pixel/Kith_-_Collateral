# Third-party assets

These are **not in git** (see `.gitignore`). Add them to a fresh clone before opening the project, keeping the folder paths below; project maps and Blueprints reference them by path.

| Folder | Source | How to get it |
|---|---|---|
| `Content/Characters/Mannequins`, `Content/ThirdPerson`, `Content/LevelPrototyping`, `Content/Input` (IA_Jump/Look/MouseLook/Move, IMC_Default, IMC_MouseLook, Touch/) | UE 5.8 Third Person template (Epic) | Content Browser → **Add → Add Feature or Content Pack → Blueprint → Third Person** |
| `Content/HouseKit` | TODO: source | TODO |
| `Content/Fab/Heavy_Tactical_Sci-Fi_Revolver_—_Game-Ready_3D_Prop` | Fab | Search Fab for "Heavy Tactical Sci-Fi Revolver", Add to Project |
| `Content/Fab/M9_Bayonet_Tactical_Knife_FREE` | Fab | Search Fab for "M9 Bayonet Tactical Knife" |
| `Content/Fab/MP9_CAD_Model` | Fab | Search Fab for "MP9 CAD Model" |
| `Content/Fab/SKS_Rifle___High_Poly` | Fab | Search Fab for "SKS Rifle High Poly" |
| `Content/Fab/Tactical_Weapon_Attachments_Starter_Pack__5_Low-Poly_PBR_Assets_` | Fab | Search Fab for "Tactical Weapon Attachments Starter Pack" |
| `Content/Fab/Tec-9_Pistol_-_High_Poly` | Fab | Search Fab for "Tec-9 Pistol High Poly" |

Project-owned content that **is** committed: `Content/Maps` (L_Proto + its external actors/objects), `Content/Input/IMC_Weapon`, `IA_Fire`, `IA_Reload`.

When you add a new third-party pack: add its folder to `.gitignore` and a row here.
