#!/usr/bin/env python3
"""Build Unreal DataTable CSVs from Docs/Content JSON. No agent needed: it's a pure transform.

One CSV per content type in contracts/content.schema.json:
  every Docs/Content/letters*.json  -> Content/Data/DT_Letters.csv   (and so on)
First column "Name" = the row id, then one column per schema field in schema order.
null -> "", bool -> True/False, arrays/objects -> JSON text. Every cell quoted, UTF-8, LF.

  python tools/build_datatables.py            write the CSVs (project_root from config.md)
  python tools/build_datatables.py --check    exit 1 if any CSV would change (no writes)
Standard library only.
"""
from __future__ import annotations

import argparse
import csv
import io
import json
import re
import sys
from pathlib import Path

CREW = Path(__file__).resolve().parent.parent


def project_root() -> Path:
    cfg = (CREW / "config.md").read_text(encoding="utf-8") if (CREW / "config.md").exists() else ""
    m = re.search(r"^\s*-?\s*project_root:\s*`?([^`#\n]+?)`?\s*(#.*)?$", cfg, re.M)
    root = Path(m.group(1).strip()) if m else Path("build")
    return root if root.is_absolute() else (CREW / root).resolve()


def cell(v) -> str:
    if v is None:
        return ""
    if isinstance(v, bool):
        return "True" if v else "False"
    if isinstance(v, (list, dict)):
        return json.dumps(v, ensure_ascii=False)
    return str(v)


def content_files(content_dir: Path, stem: str):
    # hand-written first, pipeline (*_generated_*) last, matching the validator's order
    files = [f for f in content_dir.glob("*.json") if f.stem == stem or f.stem.startswith(stem + "_")]
    return sorted(files, key=lambda f: ("_generated_" in f.name, f.name))


def build(root: Path) -> dict[Path, str]:
    schema = json.loads((CREW / "contracts" / "content.schema.json").read_text(encoding="utf-8"))
    out = {}
    for fname, spec in schema["files"].items():
        stem = Path(fname).stem
        files = content_files(root / "Docs" / "Content", stem)
        if not files:
            continue
        fields = list(spec["fields"])
        buf = io.StringIO()
        w = csv.writer(buf, quoting=csv.QUOTE_ALL, lineterminator="\n")
        w.writerow(["Name"] + fields)
        seen = set()
        for f in files:
            data = json.loads(f.read_text(encoding="utf-8"))
            for row in data.get(spec["array_key"], []):
                rid = row.get(spec["id_field"])
                if rid in seen:
                    raise SystemExit(f"duplicate id {rid} in {f.name}; fix the content first (tools/validate.py)")
                seen.add(rid)
                w.writerow([cell(rid)] + [cell(row.get(k)) for k in fields])
        dt_name = "DT_" + "".join(p.capitalize() for p in stem.split("_"))
        out[root / "Content" / "Data" / f"{dt_name}.csv"] = (buf.getvalue(), len(seen))
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true", help="report differences, write nothing")
    ap.add_argument("--root", default=None)
    a = ap.parse_args()
    root = Path(a.root).resolve() if a.root else project_root()
    tables = build(root)
    changed = []
    for path, (text, _) in tables.items():
        old = path.read_text(encoding="utf-8") if path.exists() else None
        if old != text:
            changed.append(path)
            if not a.check:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(text, encoding="utf-8", newline="\n")
    for path, (text, rows) in tables.items():
        state = ("would change" if a.check else "written") if path in changed else "unchanged"
        print(f"  {path.relative_to(root).as_posix():<34} {rows:>4} row(s)  {state}")
    print(f"DATATABLES: {len(tables)} table(s), {len(changed)} {'out of date' if a.check else 'updated'}")
    if not a.check and changed:
        try:
            sys.path.insert(0, str(Path(__file__).resolve().parent))
            import events
            events.emit("DATATABLES_REBUILT", {"tables": [p.name for p in changed]})
        except Exception:
            pass
    return 1 if (a.check and changed) else 0


if __name__ == "__main__":
    sys.exit(main())
