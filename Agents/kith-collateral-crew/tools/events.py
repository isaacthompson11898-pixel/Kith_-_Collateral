#!/usr/bin/env python3
"""Studio events: small JSON files that say what happened, so only the right lead wakes.

  python tools/events.py emit ASSET_READY asset=stall_kit_01 by=isaac
  python tools/events.py list                 inbox, oldest first, with who should wake
  python tools/events.py drain                print routing for every inbox event, then move them to processed/

The Producer drains the inbox at the start of every run and wakes only the lead in the routing table.
Tools emit events themselves (build_datatables, run.py approve, gate). Standard library only.
"""
from __future__ import annotations

import datetime as dt
import json
import shutil
import sys
from pathlib import Path

CREW = Path(__file__).resolve().parent.parent
INBOX = CREW / "events" / "inbox"
PROCESSED = CREW / "events" / "processed"

# event -> (lead to wake, what it does). Keep in step with the design doc's event table.
ROUTING = {
    "TASK_CREATED": ("owning lead", "plan contracts for the ticket"),
    "DIRECTOR_CHANGE": ("producer -> affected lead", "design lead updates the ledger first"),
    "GDD_UPDATED": ("design", "re-ingest the changed section into records; send the record diff to Isaac"),
    "DECISION_APPROVED": ("leads whose records cite it", "update records; re-check affected tickets"),
    "ASSET_READY": ("art", "blender_validate -> Blender Prep if it fails -> export"),
    "ASSET_APPROVED": ("art -> tech", "Unreal Operator imports; registry row updated"),
    "QUEST_READY": ("tech", "C++ Engineer for conditions, Unreal Operator for DataTables"),
    "CONTENT_APPROVED": ("tech", "build_datatables, then Unreal Operator re-import (live)"),
    "DATATABLES_REBUILT": ("tech", "live mode: re-import the named tables"),
    "CODE_COMMITTED": ("tech", "ue.py build, then tests"),
    "BUILD_FAILED": ("tech", "log_compress; Debug Specialist only if the error class is unknown"),
    "LEVEL_READY": ("design", "traversal checklist, screenshots, Tier 2 package"),
    "GATE_REQUESTED": ("producer", "gate.py, then QA Reviewer"),
    "APPROVAL_DECIDED": ("owning lead", "merge or rework"),
}


def emit(kind: str, data: dict | None = None) -> Path:
    kind = kind.upper()
    if kind not in ROUTING:
        raise SystemExit(f"Unknown event {kind}. Known: {', '.join(ROUTING)}")
    INBOX.mkdir(parents=True, exist_ok=True)
    ts = dt.datetime.now()
    path = INBOX / f"{ts:%Y%m%d-%H%M%S-%f}_{kind}.json"
    path.write_text(json.dumps({"event": kind, "at": ts.isoformat(timespec="seconds"), "data": data or {}}, indent=1),
                    encoding="utf-8")
    return path


def _inbox():
    return sorted(INBOX.glob("*.json")) if INBOX.exists() else []


def cmd_list(move: bool) -> int:
    items = _inbox()
    if not items:
        print("No events.")
        return 0
    for p in items:
        e = json.loads(p.read_text(encoding="utf-8"))
        lead, action = ROUTING.get(e["event"], ("?", "?"))
        data = " ".join(f"{k}={v}" for k, v in (e.get("data") or {}).items())
        print(f"  {e['at']}  {e['event']:<18} wake: {lead:<26} {action}  {data}")
        if move:
            PROCESSED.mkdir(parents=True, exist_ok=True)
            shutil.move(str(p), str(PROCESSED / p.name))
    print(f"EVENTS: {len(items)} {'drained' if move else 'waiting'}")
    return 0


def main(argv):
    if len(argv) >= 3 and argv[1] == "emit":
        data = dict(a.split("=", 1) for a in argv[3:] if "=" in a)
        print(emit(argv[2], data).relative_to(CREW).as_posix())
        return 0
    if len(argv) >= 2 and argv[1] in ("list", "drain"):
        return cmd_list(argv[1] == "drain")
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
