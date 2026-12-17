#!/usr/bin/env python3
"""Kith & Collateral safepoints: save, compare and roll back the crew's files.

Works with or without git. Standard library only, Windows friendly.

A safepoint is a zip in `_safepoints/` holding every file the crew is allowed to touch:
  crew side:   orders/ reports/ runs/ contracts/ STATUS.md PLAYTEST_LOG.md config.md CLAUDE.md
               tools/ gdd/ install-agents/ content_pipeline/ (except its runs/) .claude/
  game side:   <project_root>/Source/ Config/ Docs/Content/ Content/Data/ Content/UI/
               Content/Input/ Content/Maps/ *.uproject
(project_root comes from config.md, so live mode protects the real UE project too.)

Commands
  python tools/safepoint.py save <label>          take a safepoint
  python tools/safepoint.py list                  show safepoints, newest first
  python tools/safepoint.py diff [<sp>]           what changed since a safepoint (default: latest)
  python tools/safepoint.py lane <sp> <agent>     fail if <agent> wrote outside its own files since <sp>
  python tools/safepoint.py restore [<sp>] [--yes]  roll back to a safepoint (default: latest)
  python tools/safepoint.py prune [--keep 30]     delete old safepoints, keeps the newest N and any "baseline"/"GO"

<sp> is a safepoint name, a unique part of one (e.g. "M2-phase2"), or "latest".

Restore never deletes anything outright:
  - it first saves a "pre-restore" safepoint, so the restore itself can be undone;
  - files added since the safepoint are moved to _safepoints/_removed/<time>/, not deleted.
"""
from __future__ import annotations

import argparse
import datetime as dt
import fnmatch
import hashlib
import json
import re
import shutil
import sys
import zipfile
from pathlib import Path

CREW = Path(__file__).resolve().parent.parent
SP_DIR = CREW / "_safepoints"
MAX_FILE_BYTES = 200 * 1024 * 1024  # skip anything bigger (warned), keeps zips small

CREW_PATHS = [
    "orders", "reports", "runs", "contracts", "STATUS.md", "PLAYTEST_LOG.md", "config.md",
    "CLAUDE.md", "README.md", "DIRECTOR.md", "tools", "gdd", "install-agents", "content_pipeline", ".claude",
    "knowledge", "leads", "jobs", "packages", "events", ".mcp.json",
]
ROOT_PATHS = [
    "Source", "Config", "Docs/Content", "Content/Data", "Content/UI", "Content/Input",
    "Content/Maps", "Content/Art", "Art/Staging", "Art/Export", "Art/Scripts", "*.uproject",
]
# Isaac's masters: hashed (so a stray write is detected) but never copied into a zip.
HASH_ONLY = ["Art/Masters", "Content/World", "Content/Meshes"]
EXCLUDE = ["*/__pycache__/*", "*.pyc", "content_pipeline/runs/*", "*/.DS_Store", "*/Thumbs.db",
           "telemetry/*", "content_pipeline/latest_gap_report.*"]

# Who may write what. Keys are "crew/<path>" or "root/<path>" globs.
LANES = {
    "sd-producer": ["crew/orders/*", "crew/reports/*-gate.md", "crew/STATUS.md", "crew/runs/RUNLOG.md"],
    "sd-mechanic": ["root/Source/*", "crew/contracts/API.md", "crew/contracts/SCHEMA.md",
                    "crew/contracts/content.schema.json", "crew/reports/*-mechanic.md"],
    "sd-writer": ["root/Docs/Content/*", "crew/reports/*-writer.md"],
    "sd-integrator": ["root/Content/*", "root/Config/*", "crew/contracts/ASSETS.md",
                      "crew/reports/*-integrator.md"],
    # Lead + subcontractor studio (subcontractors are lane-checked by their contract: tools/jobs.py lane)
    "kc-lead-tech": ["crew/leads/tech/*", "crew/jobs/open/*", "crew/knowledge/records/systems/*", "crew/packages/*"],
    "kc-lead-design": ["crew/leads/design/*", "crew/jobs/open/*", "crew/knowledge/records/characters/*",
                       "crew/knowledge/records/locations/*", "crew/knowledge/records/quests/*",
                       "crew/knowledge/records/decisions/*", "crew/knowledge/INDEX.md", "crew/packages/*"],
    "kc-lead-art": ["crew/leads/art/*", "crew/jobs/open/*", "crew/knowledge/records/assets/*",
                    "crew/contracts/ASSETS.md", "crew/packages/*"],
    "kc-planner": ["crew/orders/*", "crew/jobs/results/*"],
    "kc-qa-reviewer": ["crew/reports/*-gate.md", "crew/reports/*-gate-checks.md", "crew/jobs/results/*"],
}
# Allowed but flagged for Isaac: the Producer GDD lets the Mechanic touch content during a schema migration
# (schema_version / field renames only, never the text).
LANE_CHECK = {"sd-mechanic": ["root/Docs/Content/*"]}
# Paths no agent may ever change (Isaac only).
PROTECTED = ["crew/tools/*", "crew/config.md", "crew/CLAUDE.md", "crew/gdd/*", "crew/install-agents/*",
             "crew/.claude/*", "crew/contracts/schema.lock", "crew/content_pipeline/*", "crew/PLAYTEST_LOG.md",
             "crew/jobs/toolbelts.yaml", "crew/jobs/schema/*", "crew/knowledge/L0.md", "crew/knowledge/L1/*",
             "crew/.mcp.json", "root/*.uproject", "root/Art/Masters/*", "root/Content/World/*", "root/Content/Meshes/*"]


# ---------------------------------------------------------------- helpers
def read_config():
    cfg = {}
    p = CREW / "config.md"
    if p.exists():
        for line in p.read_text(encoding="utf-8").splitlines():
            m = re.match(r"^\s*-?\s*`?(\w+)`?\s*:\s*`?([^`#]+?)`?\s*(#.*)?$", line)
            if m:
                cfg[m.group(1).strip().lower()] = m.group(2).strip()
    return cfg


def project_root() -> Path:
    root = Path(read_config().get("project_root", "build"))
    return root if root.is_absolute() else (CREW / root).resolve()


def _excluded(rel: str) -> bool:
    return any(fnmatch.fnmatch(rel, pat) or fnmatch.fnmatch("x/" + rel, pat) for pat in EXCLUDE)


def _walk(base: Path, entries, prefix: str):
    out = {}
    for entry in entries:
        targets = list(base.glob(entry)) if any(c in entry for c in "*?[") else [base / entry]
        for t in targets:
            if not t.exists():
                continue
            files = [t] if t.is_file() else [f for f in t.rglob("*") if f.is_file()]
            for f in files:
                rel = f.relative_to(base).as_posix()
                if _excluded(rel) or rel.startswith(("_safepoints/", "_backups/")):
                    continue
                out[f"{prefix}/{rel}"] = f
    return out


def tracked_files():
    """{key: Path} for every file a safepoint copies, plus hash-only master files."""
    files = _walk(CREW, CREW_PATHS, "crew")
    root = project_root()
    if root.exists():
        files.update(_walk(root, ROOT_PATHS + HASH_ONLY, "root"))
    return files


def is_hash_only(key: str) -> bool:
    return any(key.startswith(f"root/{h}/") for h in HASH_ONLY)


def key_to_path(key: str, root: Path) -> Path:
    side, rel = key.split("/", 1)
    return (CREW if side == "crew" else root) / rel


def sha(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def label_of(p: Path) -> str:
    return p.stem.split("_", 1)[1] if "_" in p.stem else p.stem


def all_safepoints():
    if not SP_DIR.exists():
        return []
    return sorted(SP_DIR.glob("*.zip"), key=lambda p: p.name, reverse=True)


def find_safepoint(name: str | None) -> Path:
    sps = all_safepoints()
    if not sps:
        sys.exit("No safepoints yet. Take one with: python tools/safepoint.py save baseline")
    if not name or name == "latest":
        return sps[0]
    exact = [p for p in sps if p.stem == name or label_of(p) == name]
    if exact:
        return exact[0]  # newest safepoint with exactly this label
    hits = [p for p in sps if name in label_of(p) and not label_of(p).startswith("pre-restore")]
    if not hits:
        hits = [p for p in sps if name in p.stem]
    if len(hits) == 1:
        return hits[0]
    if not hits:
        sys.exit(f"No safepoint matches '{name}'. Run: python tools/safepoint.py list")
    # several match: newest wins, but say so
    print(f"note: '{name}' matches {len(hits)} safepoints, using the newest: {hits[0].stem}")
    return hits[0]


def read_manifest(zpath: Path):
    with zipfile.ZipFile(zpath) as z:
        return json.loads(z.read("_manifest.json").decode("utf-8"))


# ---------------------------------------------------------------- commands
def save(label: str, quiet: bool = False) -> Path:
    SP_DIR.mkdir(exist_ok=True)
    clean = re.sub(r"[^A-Za-z0-9_.-]+", "-", label).strip("-") or "safepoint"
    stamp = dt.datetime.now().strftime("%Y%m%d-%H%M%S")
    zpath = SP_DIR / f"{stamp}_{clean}.zip"
    n = 1
    while zpath.exists():
        n += 1
        zpath = SP_DIR / f"{stamp}-{n}_{clean}.zip"
    root = project_root()
    files = tracked_files()
    manifest = {"label": label, "created": dt.datetime.now().isoformat(timespec="seconds"),
                "project_root": str(root), "config": read_config(), "files": {}, "hash_only": {}, "skipped": []}
    tmp = zpath.with_suffix(".partial")
    with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED) as z:
        for key, path in sorted(files.items()):
            if is_hash_only(key):
                manifest["hash_only"][key] = sha(path)
                continue
            size = path.stat().st_size
            if size > MAX_FILE_BYTES:
                manifest["skipped"].append(key)
                continue
            z.write(path, key)
            manifest["files"][key] = sha(path)
        z.writestr("_manifest.json", json.dumps(manifest, indent=1))
    tmp.replace(zpath)  # only a complete zip ever appears under its real name
    if not quiet:
        print(f"SAFEPOINT {zpath.stem}  ({len(manifest['files'])} files, root={root})")
        for k in manifest["skipped"]:
            print(f"  warning: skipped {k} (over {MAX_FILE_BYTES // (1024*1024)} MB)")
    return zpath


def compare(zpath: Path):
    """Return (changed, added, deleted) keys between safepoint and now."""
    man = read_manifest(zpath)
    old = dict(man["files"])
    old.update(man.get("hash_only", {}))
    now = tracked_files()
    changed = sorted(k for k in old if k in now and sha(now[k]) != old[k])
    deleted = sorted(k for k in old if k not in now)
    added = sorted(k for k in now if k not in old and k not in man.get("skipped", []))
    return changed, added, deleted


def cmd_list(_args):
    sps = all_safepoints()
    if not sps:
        print("No safepoints yet.")
        return 0
    print(f"Safepoints in {SP_DIR} (newest first):")
    for p in sps:
        try:
            m = read_manifest(p)
            print(f"  {p.stem:<55} {len(m['files']):>4} files  {p.stat().st_size // 1024:>6} KB")
        except Exception:
            print(f"  {p.stem:<55} (unreadable)")
    return 0


def cmd_diff(args):
    zpath = find_safepoint(args.safepoint)
    changed, added, deleted = compare(zpath)
    print(f"Since safepoint {zpath.stem}:")
    for label, keys in (("changed", changed), ("added", added), ("deleted", deleted)):
        for k in keys:
            print(f"  {label:<8} {k}")
    total = len(changed) + len(added) + len(deleted)
    print(f"SUMMARY: {len(changed)} changed, {len(added)} added, {len(deleted)} deleted")
    return 0 if total == 0 else 2


def _match(key: str, pats) -> bool:
    return any(fnmatch.fnmatch(key, p) for p in pats)


def cmd_lane(args):
    """Exit 1 if <agent> touched files outside its lane, or any protected file, since <sp>."""
    agent = args.agent if args.agent.startswith("sd-") else f"sd-{args.agent}"
    if agent not in LANES:
        sys.exit(f"Unknown agent '{args.agent}'. One of: {', '.join(LANES)}")
    zpath = find_safepoint(args.safepoint)
    changed, added, deleted = compare(zpath)
    touched = [("changed", k) for k in changed] + [("added", k) for k in added] + [("deleted", k) for k in deleted]
    bad, flagged = [], []
    for how, key in touched:
        if _match(key, PROTECTED):
            bad.append((how, key, "protected (Isaac only)"))
        elif _match(key, LANE_CHECK.get(agent, [])):
            flagged.append((how, key))
        elif not _match(key, LANES[agent]):
            owner = next((a for a, pats in LANES.items() if _match(key, pats)), "nobody")
            bad.append((how, key, f"owned by {owner}"))
    print(f"Lane check · {agent} · since {zpath.stem}: {len(touched)} file(s) touched")
    for how, key, why in bad:
        print(f"  [OUT OF LANE] {how:<8} {key}  ({why})")
    for how, key in flagged:
        print(f"  [CHECK] {how:<8} {key}  (allowed only for a schema-migration ticket; tell Isaac)")
    if bad:
        print(f"LANE: FAIL ({len(bad)} out-of-lane change(s)). Restore with: python tools/safepoint.py restore {zpath.stem}")
        return 1
    print("LANE: PASS")
    return 0


def cmd_restore(args):
    zpath = find_safepoint(args.safepoint)
    changed, added, deleted = compare(zpath)
    if not (changed or added or deleted):
        print(f"Nothing to restore: files already match {zpath.stem}.")
        return 0
    print(f"Restore to {zpath.stem}:")
    print(f"  {len(changed)} file(s) put back to their saved version")
    print(f"  {len(deleted)} deleted file(s) brought back")
    print(f"  {len(added)} new file(s) moved aside to _safepoints/_removed/ (not deleted)")
    for k in (changed + deleted + added)[:25]:
        print(f"    {k}")
    if len(changed + deleted + added) > 25:
        print("    ...")
    if not args.yes:
        if input("Type RESTORE to continue: ").strip() != "RESTORE":
            print("Cancelled. Nothing changed.")
            return 1
    man = read_manifest(zpath)
    added = [k for k in added if not is_hash_only(k)]  # never move Isaac's new master files
    masters = [k for k in changed + deleted if k in man.get("hash_only", {})]
    if masters:
        print("  These master files changed but safepoints don't copy them; restore them from git/LFS or your own backup:")
        for k in masters:
            print(f"    {k}")
        changed = [k for k in changed if k not in masters]
        deleted = [k for k in deleted if k not in masters]
    pre = save(f"pre-restore-of-{zpath.stem[:40]}", quiet=True)
    root = Path(man.get("project_root") or project_root())
    if root != project_root():
        print(f"note: safepoint was taken with project_root={root}; restoring there.")
    stamp = dt.datetime.now().strftime("%Y%m%d-%H%M%S")
    removed_dir = SP_DIR / "_removed" / stamp
    failed = []
    with zipfile.ZipFile(zpath) as z:
        for key in changed + deleted:
            dest = key_to_path(key, root)
            try:
                dest.parent.mkdir(parents=True, exist_ok=True)
                tmp = dest.with_name(dest.name + ".sp-tmp")
                with z.open(key) as src, tmp.open("wb") as out:
                    shutil.copyfileobj(src, out)
                tmp.replace(dest)
            except OSError as e:  # e.g. Unreal editor holding a lock on Windows
                failed.append(f"{key} ({e.__class__.__name__}: {e})")
    for key in added:
        src = key_to_path(key, root)
        dest = removed_dir / key
        try:
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.move(str(src), str(dest))
        except OSError as e:
            failed.append(f"{key} ({e.__class__.__name__}: {e})")
    for f in failed:
        print(f"  COULD NOT RESTORE {f}")
    if failed:
        print("  Close the Unreal editor (it locks files), then run the same restore again.")
    left = [[k for k in grp if k not in man.get("hash_only", {})] for grp in compare(zpath)]
    ok = not any(left)
    print(f"RESTORED to {zpath.stem}. {'Verified: files match.' if ok else 'WARNING: some files still differ, run diff.'}")
    print(f"Undo this restore with: python tools/safepoint.py restore {pre.stem}")
    if added:
        print(f"Moved-aside files are in {removed_dir}")
    return 0 if ok else 1


def cmd_prune(args):
    sps = all_safepoints()
    keep = set(sps[: args.keep])
    keep |= {p for p in sps if label_of(p).lower() == "baseline" or label_of(p).endswith("-GO")}
    gone = [p for p in sps if p not in keep]
    for p in gone:
        p.unlink()
    print(f"Pruned {len(gone)} safepoint(s); kept {len(sps) - len(gone)}.")
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(description="Kith & Collateral safepoints (save / diff / restore)")
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("save"); s.add_argument("label")
    sub.add_parser("list")
    d = sub.add_parser("diff"); d.add_argument("safepoint", nargs="?", default="latest")
    l = sub.add_parser("lane"); l.add_argument("safepoint"); l.add_argument("agent")
    r = sub.add_parser("restore"); r.add_argument("safepoint", nargs="?", default="latest")
    r.add_argument("--yes", action="store_true", help="skip the RESTORE prompt (orchestrator use)")
    p = sub.add_parser("prune"); p.add_argument("--keep", type=int, default=30)
    args = ap.parse_args(argv)
    if args.cmd == "save":
        save(args.label)
        return 0
    return {"list": cmd_list, "diff": cmd_diff, "lane": cmd_lane,
            "restore": cmd_restore, "prune": cmd_prune}[args.cmd](args)


if __name__ == "__main__":
    sys.exit(main())
