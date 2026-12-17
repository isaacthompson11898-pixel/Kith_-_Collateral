"""Export one validated Blender collection to FBX with the studio's fixed Unreal preset.

Run inside Blender (command line or via Blender MCP's saved-script rule):
  blender -b Art/Staging/stall_kit_01.blend --python tools/blender_export.py -- \
      --collection WIP_stall_kit_01 --report Art/Staging/stall_kit_01.report.json --out Art/Export/

Refuses: master files (Art/Masters/), a missing or failing validation report, or an output outside Art/Export/.
One FBX per base mesh, carrying its LODs and UCX_ collision. Metres, Z up, -Y forward, no leaf bones.
UNTESTED until its first run on Isaac's PC: report anything odd in the contract result.
"""
from __future__ import annotations

import json
import os
import sys


def main(argv):
    import argparse
    import re
    import bpy
    args = argv[argv.index("--") + 1:] if "--" in argv else []
    ap = argparse.ArgumentParser(prog="blender_export")
    ap.add_argument("--collection", required=True)
    ap.add_argument("--report", required=True, help="JSON written by blender_validate.py")
    ap.add_argument("--out", required=True, help="folder under Art/Export/")
    a = ap.parse_args(args)
    if "/Art/Masters/" in bpy.data.filepath.replace("\\", "/"):
        raise SystemExit("REFUSED: master file. Export from a staging copy.")
    if "/Art/Export" not in os.path.abspath(a.out).replace("\\", "/") + "/":
        raise SystemExit("REFUSED: exports go to Art/Export/ only.")
    with open(a.report, encoding="utf-8") as fh:
        rep = json.load(fh)
    if rep.get("status") != "PASS" or rep.get("collection") != a.collection:
        raise SystemExit("REFUSED: no passing blender_validate report for this collection.")
    col = bpy.data.collections[a.collection]
    os.makedirs(a.out, exist_ok=True)
    meshes = [o for o in col.all_objects if o.type == "MESH"]
    bases = [o for o in meshes if not o.name.startswith("UCX_") and not re.search(r"_LOD\d$", o.name)]
    written = []
    for base in bases:
        group = [o for o in meshes if o is base or o.name.startswith(base.name + "_LOD")
                 or o.name.startswith(f"UCX_{base.name}_")]
        bpy.ops.object.select_all(action="DESELECT")  # selection only; nothing is deleted
        for o in group:
            o.select_set(True)
        bpy.context.view_layer.objects.active = base
        path = os.path.join(a.out, f"{base.name}.fbx")
        bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"},
                                 apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
                                 axis_forward="-Y", axis_up="Z", mesh_smooth_type="FACE",
                                 use_mesh_modifiers=True, add_leaf_bones=False, bake_anim=False)
        written.append(path)
    print(json.dumps({"exported": written}, indent=1))
    print(f"BLENDER_EXPORT: {len(written)} file(s)")


if __name__ == "__main__":
    main(sys.argv)
