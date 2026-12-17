"""Validate one Blender collection before export. Deterministic: no agent judgment.

Run inside Blender, either from the command line:
  blender -b Art/Staging/stall_kit_01.blend --python tools/blender_validate.py -- \
      --collection WIP_stall_kit_01 --tris 1500 --dims 2.5,0.95,1.1 --out Art/Staging/stall_kit_01.report.json
or through Blender MCP (the saved-script rule): execute
  import runpy, sys; sys.argv = ["x", "--", "--collection", "WIP_stall_kit_01", "--tris", "1500"]
  runpy.run_path(r"<crew>/tools/blender_validate.py", run_name="__main__")

Checks per mesh (UCX_ collision meshes are checked as collision, not as render meshes):
  naming (SM_<Category>_<Name>[_<Var>]), no .001 duplicates, applied scale/rotation, triangle budget,
  LOD1 when over 2,000 tris, UV0 present, no empty material slots, non-manifold edges, loose vertices,
  zero-area faces, inconsistent normals, a UCX_ collision per mesh, collection size vs the record (±10%).
--render writes a 1024 px preview PNG next to the report (for Tier 2 packages).
The decision logic (evaluate) is plain Python and tested without Blender.
"""
from __future__ import annotations

import json
import re
import sys

NAME_RX = re.compile(r"^SM_[A-Za-z0-9]+_[A-Za-z0-9]+(?:_[A-Za-z0-9]+)?(?:_LOD\d)?$")
LOD_THRESHOLD = 2000
EPS = 1e-4


def evaluate(objects: list[dict], tri_budget: int | None = None, dims: tuple | None = None,
             bbox: tuple | None = None) -> dict:
    """objects: [{name, type, scale, rotation, tris, uv_layers, empty_slots, nonmanifold,
                  loose_verts, zero_faces, flipped}] -> report dict."""
    errors, warnings = [], []
    meshes = [o for o in objects if o["type"] == "MESH" and not o["name"].startswith("UCX_")]
    ucx = [o["name"] for o in objects if o["type"] == "MESH" and o["name"].startswith("UCX_")]
    base_meshes = [m for m in meshes if not re.search(r"_LOD\d$", m["name"])]
    names = {m["name"] for m in meshes}
    if not meshes:
        errors.append("collection has no meshes")
    for m in meshes:
        n = m["name"]
        if re.search(r"\.\d{3}$", n):
            errors.append(f"{n}: duplicate-name suffix (.001); rename it")
        elif not NAME_RX.match(n):
            errors.append(f"{n}: name doesn't follow SM_<Category>_<Name>[_<Var>]")
        if any(abs(s - 1.0) > EPS for s in m["scale"]):
            errors.append(f"{n}: scale not applied {tuple(round(s, 3) for s in m['scale'])}")
        if any(abs(r) > EPS for r in m["rotation"]):
            errors.append(f"{n}: rotation not applied")
        if m["uv_layers"] < 1:
            errors.append(f"{n}: no UV map")
        if m["empty_slots"]:
            errors.append(f"{n}: {m['empty_slots']} empty material slot(s)")
        if m["nonmanifold"]:
            errors.append(f"{n}: {m['nonmanifold']} non-manifold edge(s)")
        if m.get("open_edges"):
            warnings.append(f"{n}: {m['open_edges']} open (boundary) edge(s); fine for floors/planes, check closed props")
        if m["loose_verts"]:
            warnings.append(f"{n}: {m['loose_verts']} loose vertex/vertices")
        if m["zero_faces"]:
            errors.append(f"{n}: {m['zero_faces']} zero-area face(s)")
        if m["flipped"]:
            errors.append(f"{n}: {m['flipped']} face(s) with inconsistent normals")
    for m in base_meshes:
        n = m["name"]
        if tri_budget and m["tris"] > tri_budget:
            errors.append(f"{n}: {m['tris']} tris over budget {tri_budget}")
        if m["tris"] > LOD_THRESHOLD and f"{n}_LOD1" not in names:
            errors.append(f"{n}: {m['tris']} tris needs {n}_LOD1")
        if f"{n}_LOD1" in names:
            lod = next(x for x in meshes if x["name"] == f"{n}_LOD1")
            if lod["tris"] > 0.6 * m["tris"]:
                warnings.append(f"{n}_LOD1: {lod['tris']} tris is more than 60% of LOD0")
        if not any(u.startswith(f"UCX_{n}_") for u in ucx):
            errors.append(f"{n}: no UCX_{n}_NN collision mesh")
    if dims and bbox:
        for axis, want, got in zip("XYZ", dims, bbox):
            if want and abs(got - want) > 0.10 * want:
                errors.append(f"size {axis}: {got:.3f} m vs record {want:.3f} m (more than 10% off; check scale/units)")
    total = sum(m["tris"] for m in base_meshes)
    return {"status": "PASS" if not errors else "FAIL", "errors": errors, "warnings": warnings,
            "meshes": len(base_meshes), "lods": len(meshes) - len(base_meshes), "collision": len(ucx),
            "tris_total": total, "bbox_m": [round(v, 3) for v in bbox] if bbox else None}


# ---------------------------------------------------------------- Blender adapter (needs bpy)
def extract(collection_name: str):
    import bpy
    import bmesh
    from mathutils import Vector
    col = bpy.data.collections.get(collection_name)
    if col is None:
        raise SystemExit(f"No collection named {collection_name!r} in {bpy.data.filepath}")
    objs, lo, hi = [], Vector((1e9, 1e9, 1e9)), Vector((-1e9, -1e9, -1e9))
    deps = bpy.context.evaluated_depsgraph_get()
    for ob in col.all_objects:
        d = {"name": ob.name, "type": ob.type, "scale": tuple(ob.scale), "rotation": tuple(ob.rotation_euler),
             "tris": 0, "uv_layers": 0, "empty_slots": 0, "nonmanifold": 0, "loose_verts": 0, "zero_faces": 0,
             "flipped": 0}
        if ob.type == "MESH":
            me = ob.evaluated_get(deps).to_mesh()
            bm = bmesh.new()
            bm.from_mesh(me)
            d["tris"] = sum(len(f.verts) - 2 for f in bm.faces)
            d["uv_layers"] = len(me.uv_layers)
            d["empty_slots"] = sum(1 for s in ob.material_slots if s.material is None)
            # true non-manifold: edges shared by 3+ faces, or wire edges with none; open boundaries are only a warning
            d["nonmanifold"] = sum(1 for e in bm.edges if len(e.link_faces) not in (1, 2))
            d["open_edges"] = sum(1 for e in bm.edges if len(e.link_faces) == 1)
            d["loose_verts"] = sum(1 for v in bm.verts if not v.link_edges)
            d["zero_faces"] = sum(1 for f in bm.faces if f.calc_area() < 1e-8)
            before = [f.normal.copy() for f in bm.faces]
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
            d["flipped"] = sum(1 for f, n in zip(bm.faces, before) if f.normal.dot(n) < 0)
            # flipped counts the smaller side, so a fully inverted mesh still shows up
            d["flipped"] = min(d["flipped"], len(before) - d["flipped"]) if before else 0
            bm.free()
            ob.evaluated_get(deps).to_mesh_clear()
            if not ob.name.startswith("UCX_"):
                for corner in ob.bound_box:
                    w = ob.matrix_world @ Vector(corner)
                    lo = Vector(map(min, lo, w))
                    hi = Vector(map(max, hi, w))
        objs.append(d)
    bbox = tuple(hi - lo) if hi.x > lo.x else None
    return objs, bbox


def render_preview(collection_name: str, path: str):
    import bpy
    scene = bpy.context.scene
    scene.render.resolution_x = scene.render.resolution_y = 1024
    scene.render.filepath = path
    for ob in bpy.data.objects:
        ob.hide_render = ob.name not in bpy.data.collections[collection_name].all_objects
    bpy.ops.render.opengl(write_still=True)


def main(argv):
    import argparse
    args = argv[argv.index("--") + 1:] if "--" in argv else []
    ap = argparse.ArgumentParser(prog="blender_validate")
    ap.add_argument("--collection", required=True)
    ap.add_argument("--tris", type=int, default=None)
    ap.add_argument("--dims", default=None, help="L,W,H metres from the asset record")
    ap.add_argument("--out", default=None)
    ap.add_argument("--render", action="store_true")
    a = ap.parse_args(args)
    import bpy
    if "/Art/Masters/" in bpy.data.filepath.replace("\\", "/"):
        raise SystemExit("REFUSED: this is a master file. Validate a staging copy in Art/Staging/.")
    objs, bbox = extract(a.collection)
    dims = tuple(float(x) for x in a.dims.split(",")) if a.dims else None
    rep = evaluate(objs, a.tris, dims, bbox)
    rep["collection"] = a.collection
    rep["file"] = bpy.data.filepath
    if a.render and a.out:
        png = a.out.rsplit(".", 1)[0] + ".png"
        render_preview(a.collection, png)
        rep["preview"] = png
    text = json.dumps(rep, indent=1)
    if a.out:
        with open(a.out, "w", encoding="utf-8") as fh:
            fh.write(text)
    print(text)
    print(f"BLENDER_VALIDATE: {rep['status']} ({len(rep['errors'])} error(s), {len(rep['warnings'])} warning(s))")


if __name__ == "__main__":
    main(sys.argv)
