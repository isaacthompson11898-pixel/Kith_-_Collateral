#!/usr/bin/env python3
"""Knowledge base tool: the leads' get_*() calls, record checks and the index.

Records live in knowledge/records/<type>/<id>.yaml (L2). One record per call; never a folder.

  python tools/kb.py get character/ren_vale        print one record
  python tools/kb.py get DEC-0012                 decisions can be named by ID alone
  python tools/kb.py list characters              ids + one line each
  python tools/kb.py find "lamp cell"             record ids whose text contains the words
  python tools/kb.py check                        validate every record (exit 1 on problems)
  python tools/kb.py index                        rebuild knowledge/INDEX.md (the decision ledger + record list)
  python tools/kb.py size                         token estimate of L0, each L1 and records

Needs PyYAML:  python -m pip install --user pyyaml
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

try:
    import yaml
except ImportError:  # pragma: no cover
    sys.exit("PyYAML is missing. Run:  python -m pip install --user pyyaml")

CREW = Path(__file__).resolve().parent.parent
KB = CREW / "knowledge"
REC = KB / "records"
TYPES = {"character": "characters", "location": "locations", "system": "systems",
         "quest": "quests", "decision": "decisions", "asset": "assets"}
REQUIRED = {"id", "owner", "source"}
OWNERS = {"design", "tech", "art", "producer", "isaac"}


def tokens(text: str) -> int:
    return round(len(text) / 4)  # rough: about 4 characters per token


def path_for(rid: str) -> Path:
    if re.fullmatch(r"DEC-\d{4}", rid):
        rid = f"decision/{rid}"
    if "/" not in rid:
        raise SystemExit(f"Record ids look like <type>/<name>, e.g. character/ren_vale (got '{rid}')")
    typ, name = rid.split("/", 1)
    if typ not in TYPES:
        raise SystemExit(f"Unknown record type '{typ}'. One of: {', '.join(TYPES)}")
    return REC / TYPES[typ] / f"{name}.yaml"


def load(p: Path) -> dict:
    with p.open(encoding="utf-8") as fh:
        return yaml.safe_load(fh) or {}


def all_records():
    for typ, folder in TYPES.items():
        for p in sorted((REC / folder).glob("*.yaml")):
            yield typ, p


def open_needs() -> set[str]:
    st = CREW / "STATUS.md"
    out = set()
    if st.exists():
        for line in st.read_text(encoding="utf-8").splitlines():
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if len(cells) >= 6 and re.fullmatch(r"N\d+", cells[0]) and not cells[-1]:
                out.add(cells[0])
    return out


def cmd_get(rid: str) -> int:
    p = path_for(rid)
    if not p.exists():
        print(f"NOT FOUND: {rid}. Raise DEPENDENCY_REQUIRED to the owning lead (it creates the record from L3 once).")
        return 2
    print(p.read_text(encoding="utf-8").rstrip())
    return 0


def cmd_list(folder: str) -> int:
    folder = TYPES.get(folder, folder)
    for p in sorted((REC / folder).glob("*.yaml")):
        d = load(p)
        label = d.get("name") or d.get("title") or ""
        status = d.get("status") or d.get("canon_status") or ""
        print(f"{d.get('id', p.stem):<34} {status:<12} {label}")
    return 0


def cmd_find(words: str) -> int:
    needle = words.lower()
    hits = 0
    for _, p in all_records():
        if needle in p.read_text(encoding="utf-8").lower():
            print(load(p).get("id", p.stem))
            hits += 1
    if not hits:
        print("no records match")
    return 0


def cmd_check() -> int:
    problems = []
    ids = set()
    recs = {}
    for typ, p in all_records():
        try:
            d = load(p)
        except yaml.YAMLError as e:
            problems.append(f"{p.relative_to(CREW)}: invalid YAML ({e.__class__.__name__})")
            continue
        recs[p] = (typ, d)
        rid = d.get("id")
        want = f"{typ}/{p.stem}"
        if rid != want:
            problems.append(f"{p.relative_to(CREW)}: id is {rid!r}, expected {want!r}")
        ids.add(want)
        missing = REQUIRED - set(d)
        if missing:
            problems.append(f"{want}: missing {sorted(missing)}")
        if d.get("owner") not in OWNERS:
            problems.append(f"{want}: owner {d.get('owner')!r} not one of {sorted(OWNERS)}")
        if typ != "decision" and "canon_status" not in d:
            problems.append(f"{want}: missing canon_status")
    needs = open_needs()
    for p, (typ, d) in recs.items():
        rid = d.get("id")
        if typ == "character":
            if d.get("hub") != "road" and f"location/{d.get('hub')}" not in ids:
                problems.append(f"{rid}: hub {d.get('hub')} has no location record")
        if typ == "location":
            for n in d.get("npcs", []):
                if f"character/{n}" not in ids:
                    problems.append(f"{rid}: npc {n} has no character record")
        rn = set(d.get("open_needs") or [])
        if rn and d.get("canon_status") == "approved":
            problems.append(f"{rid}: approved but rests on open needs {sorted(rn)}")
        closed = rn - needs
        if closed and needs:
            problems.append(f"{rid}: open_needs {sorted(closed)} are closed in STATUS.md; update the record")
        if typ == "decision" and d.get("status") == "approved" and not d.get("approved_by"):
            problems.append(f"{rid}: approved without approved_by")
        text = p.read_text(encoding="utf-8")
        for ref in set(re.findall(r"\b(character|location|system|quest|decision|asset)/([a-z0-9_\-A-Z]+)", text)):
            if f"{ref[0]}/{ref[1]}" not in ids:
                problems.append(f"{rid}: points at missing record {ref[0]}/{ref[1]}")
    for d in sorted(set(re.findall(r"DEC-\d{4}", (KB / "L0.md").read_text(encoding="utf-8")))):
        if f"decision/{d}" not in ids:
            problems.append(f"L0.md cites {d}, which has no record")
    print(f"Knowledge check: {len(recs)} record(s)")
    for pr in problems:
        print(f"  [FAIL] {pr}")
    print(f"KB: {'PASS' if not problems else 'FAIL'} ({len(problems)} problem(s))")
    return 1 if problems else 0


def cmd_index() -> int:
    lines = ["# Knowledge index", "Generated by `python tools/kb.py index`. Do not edit by hand.", "",
             "## Decision ledger", "", "| ID | Status | Area | Title | Need |", "| --- | --- | --- | --- | --- |"]
    for p in sorted((REC / "decisions").glob("*.yaml")):
        d = load(p)
        lines.append(f"| {p.stem} | {d.get('status')} | {d.get('area', '')} | {d.get('title', '')} | {d.get('need') or ''} |")
    for typ, folder in TYPES.items():
        if typ == "decision":
            continue
        lines += ["", f"## {folder.capitalize()}", "", "| ID | Status | Name |", "| --- | --- | --- |"]
        for p in sorted((REC / folder).glob("*.yaml")):
            d = load(p)
            st = d.get("canon_status", "")
            if d.get("state"):
                st = f"{st} · {d['state']}"
            lines.append(f"| {d.get('id')} | {st} | {d.get('name', '')} |")
    (KB / "INDEX.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Wrote {(KB / 'INDEX.md').relative_to(CREW)}")
    return 0


def cmd_size() -> int:
    total = 0
    for p in [KB / "L0.md", *sorted((KB / "L1").glob("*.md"))]:
        t = tokens(p.read_text(encoding="utf-8"))
        print(f"  {str(p.relative_to(CREW)):<40} ~{t:>5} tokens")
    sizes = [tokens(p.read_text(encoding='utf-8')) for _, p in all_records()]
    if sizes:
        print(f"  records: {len(sizes)} files, ~{min(sizes)}-{max(sizes)} tokens each, ~{sum(sizes)} total")
    return 0


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    cmd, rest = argv[1], argv[2:]
    if cmd == "get" and rest:
        return cmd_get(rest[0])
    if cmd == "list" and rest:
        return cmd_list(rest[0])
    if cmd == "find" and rest:
        return cmd_find(" ".join(rest))
    if cmd == "check":
        return cmd_check()
    if cmd == "index":
        return cmd_index()
    if cmd == "size":
        return cmd_size()
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
