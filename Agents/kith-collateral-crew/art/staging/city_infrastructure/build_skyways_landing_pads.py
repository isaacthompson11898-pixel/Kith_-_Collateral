"""CITY-BLADE-01 kit: builds the skyway and landing-pad pieces, validates them with the studio checker, saves the
staging .blend and exports FBX.

Run headless:  G:/Blender/blender.exe -b --factory-startup --python build_skyways_landing_pads.py
Pieces (metres, Z up, origin at the base centre), two material slots each (Body, Light):
  SM_Skyway_LandingPad  20 x 20 m pad: 0.6 m deck, low rim, edge and touchdown light strips, four corner beacons.
  SM_Skyway_LaneGate    30 m wide, 14 m tall open frame (opening centred 7 m up), light strips round the opening.
  SM_Skyway_Beacon      lane-marker post with a light head.
"""
import json
import os
import runpy
import sys

import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
CREW = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
BLEND = os.path.join(HERE, "skyways_landing_pads.blend")
REPORT = os.path.join(HERE, "skyways_landing_pads.report.json")
OUT = os.path.join(CREW, "art", "exports", "city_infrastructure", "skyways_landing_pads")
COLLECTION = "WIP_skyways_landing_pads"

bpy.ops.wm.read_factory_settings(use_empty=True)
col = bpy.data.collections.new(COLLECTION)
bpy.context.scene.collection.children.link(col)
MATS = [bpy.data.materials.new("Body"), bpy.data.materials.new("Light")]


def box(name, center, size):
    """A closed, UV-mapped box with its scale applied."""
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=center)
    o = bpy.context.active_object
    o.name = name
    o.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    return o


def build(name, parts, collision):
    """parts: (center, size, slot 0 Body / 1 Light) boxes joined into one mesh; collision: boxes for UCX_ hulls."""
    objs = []
    for i, (c, s, slot) in enumerate(parts):
        o = box(f"{name}_p{i}", c, s)
        for p in o.data.polygons:
            p.material_index = slot
        o.data.materials.append(MATS[0])
        o.data.materials.append(MATS[1])
        objs.append(o)
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    base = bpy.context.active_object
    base.name = base.data.name = name
    bpy.context.scene.collection.objects.unlink(base)
    col.objects.link(base)
    for j, (c, s) in enumerate(collision):
        u = box(f"UCX_{name}_{j:02d}", c, s)
        u.data.materials.append(MATS[0])
        bpy.context.scene.collection.objects.unlink(u)
        col.objects.link(u)


pad = [((0, 0, 0.3), (20, 20, 0.6), 0)]
for c, s in (((0, 9.85, 0.8), (20, 0.3, 0.4)), ((0, -9.85, 0.8), (20, 0.3, 0.4)),
             ((9.85, 0, 0.8), (0.3, 19.4, 0.4)), ((-9.85, 0, 0.8), (0.3, 19.4, 0.4))):
    pad.append((c, s, 0))
for c, s in (((0, 9.5, 0.62), (18.6, 0.2, 0.04)), ((0, -9.5, 0.62), (18.6, 0.2, 0.04)),
             ((9.5, 0, 0.62), (0.2, 18.6, 0.04)), ((-9.5, 0, 0.62), (0.2, 18.6, 0.04)),
             ((0, 3, 0.62), (6.2, 0.2, 0.04)), ((0, -3, 0.62), (6.2, 0.2, 0.04)),
             ((3, 0, 0.62), (0.2, 5.8, 0.04)), ((-3, 0, 0.62), (0.2, 5.8, 0.04))):
    pad.append((c, s, 1))
for cx in (-9.6, 9.6):
    for cy in (-9.6, 9.6):
        pad.append(((cx, cy, 1.4), (0.5, 0.5, 1.6), 0))
        pad.append(((cx, cy, 2.35), (0.6, 0.6, 0.3), 1))
build("SM_Skyway_LandingPad", pad, [((0, 0, 0.5), (20, 20, 1.0))])

posts = [((-14.4, 0, 7), (1.2, 1.2, 14)), ((14.4, 0, 7), (1.2, 1.2, 14)), ((0, 0, 13.4), (27.6, 1.2, 1.2)), ((0, 0, 0.6), (27.6, 1.2, 1.2))]
gate = [(c, s, 0) for c, s in posts] + [
    ((-13.75, 0, 7), (0.1, 0.6, 11.4), 1), ((13.75, 0, 7), (0.1, 0.6, 11.4), 1),
    ((0, 0, 12.75), (27.4, 0.6, 0.1), 1), ((0, 0, 1.25), (27.4, 0.6, 0.1), 1)]
build("SM_Skyway_LaneGate", gate, posts)

build("SM_Skyway_Beacon", [((0, 0, 1.25), (0.6, 0.6, 2.5), 0), ((0, 0, 2.75), (1.0, 1.0, 0.5), 1)], [((0, 0, 1.5), (1.0, 1.0, 3.0))])

os.makedirs(HERE, exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=BLEND)

# The studio's deterministic checker, then its FBX preset (blender_export.py's settings; that tool only writes under
# Art/Export/, while this order names art/exports/).
sys.argv = ["blender_validate", "--", "--collection", COLLECTION, "--tris", "2000", "--out", REPORT]
runpy.run_path(os.path.join(CREW, "tools", "blender_validate.py"), run_name="__main__")
with open(REPORT, encoding="utf-8") as fh:
    rep = json.load(fh)
print("VALIDATION", rep["status"], rep.get("errors"), rep.get("warnings"))
if rep["status"] != "PASS":
    raise SystemExit(1)
os.makedirs(OUT, exist_ok=True)
for base in [o for o in col.all_objects if o.type == "MESH" and not o.name.startswith("UCX_")]:
    bpy.ops.object.select_all(action="DESELECT")
    for o in col.all_objects:
        if o is base or o.name.startswith(f"UCX_{base.name}_"):
            o.select_set(True)
    bpy.context.view_layer.objects.active = base
    path = os.path.join(OUT, f"{base.name}.fbx")
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"},
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
                             axis_forward="-Y", axis_up="Z", mesh_smooth_type="FACE",
                             use_mesh_modifiers=True, add_leaf_bones=False, bake_anim=False)
    print("EXPORTED", path)
