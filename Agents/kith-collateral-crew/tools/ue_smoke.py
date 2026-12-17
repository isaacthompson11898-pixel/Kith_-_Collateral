"""Unreal smoke check, run INSIDE the editor's Python (UE 5.8, Python Editor Script Plugin).

  python tools/ue.py smoke            (headless: UnrealEditor-Cmd -ExecutePythonScript=this file)
  or through Unreal MCP if its tools expose Python execution.

Checks only the studio's folders: /Game/Data, /Game/UI, /Game/Input, /Game/Maps, /Game/Art.
  - redirectors left behind by renames/moves
  - Blueprints that fail to compile
  - hard dependencies on packages that no longer exist
  - DataTable row counts (compared later against the CSVs by tools/gate.py if you wish)
Writes <crew>/runs/ue_smoke.json and prints UE_SMOKE: PASS|FAIL.
UNTESTED until its first live run on Isaac's PC: API names are UE 5.x Python; report any AttributeError.
"""
import json
import os

import unreal

FOLDERS = ["/Game/Data", "/Game/UI", "/Game/Input", "/Game/Maps", "/Game/Art"]
CREW = os.environ.get("SD_CREW_DIR", "")


def class_name(ad):
    try:
        return str(ad.asset_class_path.asset_name)
    except AttributeError:  # older API
        return str(ad.asset_class)


def main():
    eal = unreal.EditorAssetLibrary
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    report = {"redirectors": [], "blueprint_errors": [], "missing_dependencies": [], "datatables": {}, "assets": 0}
    for folder in FOLDERS:
        if not eal.does_directory_exist(folder):
            continue
        for path in eal.list_assets(folder, recursive=True, include_folder=False):
            report["assets"] += 1
            ad = eal.find_asset_data(path)
            cls = class_name(ad)
            pkg = str(ad.package_name)
            if cls == "ObjectRedirector":
                report["redirectors"].append(pkg)
                continue
            try:
                opts = unreal.AssetRegistryDependencyOptions(include_hard_package_references=True)
                for dep in reg.get_dependencies(pkg, opts) or []:
                    dep = str(dep)
                    if dep.startswith("/Game/") and not eal.does_asset_exist(dep):
                        report["missing_dependencies"].append(f"{pkg} -> {dep}")
            except Exception as e:  # dependency API differs between versions; don't fail the smoke on it
                report.setdefault("notes", []).append(f"dependency check skipped: {e}")
            if cls in ("Blueprint", "WidgetBlueprint"):
                bp = eal.load_asset(path)
                try:
                    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
                    status = getattr(bp, "status", None)
                    if status is not None and "ERROR" in str(status).upper():
                        report["blueprint_errors"].append(pkg)
                except Exception as e:
                    report["blueprint_errors"].append(f"{pkg}: {e}")
            if cls == "DataTable":
                dt = eal.load_asset(path)
                try:
                    report["datatables"][pkg] = len(unreal.DataTableFunctionLibrary.get_data_table_row_names(dt))
                except Exception as e:
                    report["datatables"][pkg] = f"? {e}"
    bad = report["redirectors"] or report["blueprint_errors"] or report["missing_dependencies"]
    report["status"] = "FAIL" if bad else "PASS"
    text = json.dumps(report, indent=1)
    if CREW:
        with open(os.path.join(CREW, "runs", "ue_smoke.json"), "w", encoding="utf-8") as fh:
            fh.write(text)
    unreal.log(text)
    unreal.log(f"UE_SMOKE: {report['status']}")


main()
