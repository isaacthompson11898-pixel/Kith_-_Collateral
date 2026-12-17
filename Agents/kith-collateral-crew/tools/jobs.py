#!/usr/bin/env python3
"""Contracts between leads and subcontractors (the studio's work packages).

  python tools/jobs.py new <lead> <specialist>        write a contract template in jobs/open/, print its path
  python tools/jobs.py check <contract.yaml>          refuse a malformed or out-of-toolbelt contract
  python tools/jobs.py check-result <result.yaml>     refuse a malformed result
  python tools/jobs.py lane <safepoint> <contract>    fail if the specialist touched files outside the contract
  python tools/jobs.py close <contract id> <ACCEPT|REWORK|ESCALATE|DEPENDENCY> [--tokens N]
                                                      archive + log usage (N = the call's real token count, if shown)
  python tools/jobs.py status                         open contracts and their results

Folders: jobs/open/<id>.yaml · jobs/results/<id>.result.yaml · jobs/done/<M>/ · telemetry/usage.jsonl
Path rule in contracts: "crew/..." = the crew folder; anything else = project_root (config.md).
Needs PyYAML: python -m pip install --user pyyaml
"""
from __future__ import annotations

import datetime as dt
import fnmatch
import json
import re
import shutil
import sys
from pathlib import Path

try:
    import yaml
except ImportError:  # pragma: no cover
    sys.exit("PyYAML is missing. Run:  python -m pip install --user pyyaml")

CREW = Path(__file__).resolve().parent.parent
JOBS = CREW / "jobs"
OPEN, RESULTS, DONE = JOBS / "open", JOBS / "results", JOBS / "done"
TELEMETRY = CREW / "telemetry" / "usage.jsonl"
sys.path.insert(0, str(Path(__file__).resolve().parent))

LEADS = {"producer", "tech", "design", "art"}
TIERS = {"low", "medium", "high"}
RESULT_STATUS = {"COMPLETE", "PARTIAL", "BLOCKED", "FAILED", "DEPENDENCY_REQUIRED"}
CONTRACT_REQUIRED = ["contract_id", "requested_by", "task_owner", "specialist", "objective", "reason",
                     "context", "inputs", "constraints", "tools_allowed", "files_allowed", "files_forbidden",
                     "expected_output", "acceptance_criteria", "validation_required", "approval_level",
                     "model_tier", "token_budget", "max_attempts", "escalation_conditions"]
RESULT_REQUIRED = ["contract_id", "status", "summary", "files_changed", "validation", "acceptance",
                   "issues", "dependency_required", "escalation", "usage"]


def load(p: Path) -> dict:
    with Path(p).open(encoding="utf-8") as fh:
        d = yaml.safe_load(fh)
    if not isinstance(d, dict):
        raise SystemExit(f"{p}: not a YAML mapping")
    return d


def toolbelts() -> dict:
    return load(JOBS / "toolbelts.yaml")


def milestone() -> str:
    cfg = (CREW / "config.md").read_text(encoding="utf-8") if (CREW / "config.md").exists() else ""
    m = re.search(r"^\s*-?\s*milestone:\s*`?(\w+)", cfg, re.M)
    return m.group(1) if m else "M0"


def key_for(pattern: str) -> str:
    """Map a contract path pattern to a safepoint key pattern."""
    pattern = pattern.replace("\\", "/").lstrip("./")
    if pattern.startswith("crew/"):
        return pattern
    return "root/" + pattern


def glob_match(key: str, pattern: str) -> bool:
    pat = key_for(pattern)
    return fnmatch.fnmatch(key, pat) or fnmatch.fnmatch(key, pat.replace("**/", "*").replace("/**", "/*"))


# ------------------------------------------------------------------ new
def cmd_new(lead: str, specialist: str) -> int:
    tb = toolbelts()
    if lead not in tb["leads"] or specialist not in tb["leads"][lead]:
        print(f"REFUSED: {lead} may request only {tb['leads'].get(lead, [])}")
        return 1
    spec = tb["specialists"][specialist]
    OPEN.mkdir(parents=True, exist_ok=True)
    m = milestone()
    existing = [p.stem for d in (OPEN, DONE) for p in d.rglob(f"C-{m}-*.yaml")]
    nums = [int(x.split("-")[2].split(".")[0]) for x in existing if re.match(rf"C-{m}-\d+", x)]
    cid = f"C-{m}-{(max(nums) + 1) if nums else 1:04d}"
    tmpl = {
        "contract_id": cid, "requested_by": lead, "task_owner": lead, "specialist": specialist,
        "ticket": "", "objective": "", "reason": "", "decisions": [],
        "context": {"records": [], "l1": spec.get("l1"), "l3": []},
        "references": [], "inputs": [], "constraints": [],
        "tools_allowed": list(spec["tools"]), "files_allowed": [], "files_forbidden": [],
        "expected_output": [], "acceptance_criteria": [], "validation_required": [],
        "approval_level": 1, "model_tier": spec.get("default_tier", "medium"),
        "token_budget": min(10000, spec["max_tokens"]), "max_attempts": 2,
        "escalation_conditions": [], "deadline": None,
    }
    path = OPEN / f"{cid}.yaml"
    with path.open("w", encoding="utf-8") as fh:
        yaml.safe_dump(tmpl, fh, sort_keys=False, allow_unicode=True, width=110)
    print(path.relative_to(CREW).as_posix())
    return 0


# ------------------------------------------------------------------ check
def check_contract(d: dict) -> list[str]:
    tb = toolbelts()
    errs = []
    for f in CONTRACT_REQUIRED:
        if f not in d:
            errs.append(f"missing field '{f}'")
    if errs:
        return errs
    lead, owner, spec = d["requested_by"], d["task_owner"], d["specialist"]
    if lead not in LEADS:
        errs.append(f"requested_by '{lead}' is not a lead")
    if owner not in LEADS:
        errs.append(f"task_owner '{owner}' is not a lead (exactly one accountable lead)")
    if spec not in tb["leads"].get(lead, []):
        errs.append(f"{lead} may not request {spec}; allowed: {tb['leads'].get(lead, [])}")
    sdef = tb["specialists"].get(spec)
    if not sdef:
        errs.append(f"unknown specialist '{spec}'")
        return errs
    for f in ("objective", "reason"):
        if not str(d.get(f) or "").strip():
            errs.append(f"'{f}' is empty")
    if len(str(d.get("objective", ""))) > 200:
        errs.append("objective longer than 200 characters: split the work")
    for f in ("files_allowed", "acceptance_criteria", "expected_output"):
        if not d.get(f):
            errs.append(f"'{f}' is empty")
    bad_tools = [t for t in d.get("tools_allowed") or [] if t not in sdef["tools"]]
    if bad_tools:
        errs.append(f"tools not in {spec}'s toolbelt: {bad_tools}")
    for pat in d.get("files_allowed") or []:
        if pat.strip() in ("**", "*", "crew/**", "crew/*", "/"):
            errs.append(f"files_allowed '{pat}' is the whole tree: be specific")
        for never in tb.get("never_allow", []):
            if fnmatch.fnmatch(key_for(pat), key_for(never)) or pat == never or (
                    pat.split("*")[0] and key_for(never).startswith(key_for(pat.split("*")[0]))):
                errs.append(f"files_allowed '{pat}' overlaps protected '{never}'")
    if d.get("approval_level") not in (0, 1, 2, 3):
        errs.append("approval_level must be 0-3")
    if d.get("approval_level") == 3:
        errs.append("Tier 3 work needs Isaac's yes before any contract exists")
    if d.get("model_tier") not in TIERS:
        errs.append(f"model_tier must be one of {sorted(TIERS)}")
    tb_max = sdef["max_tokens"]
    if not isinstance(d.get("token_budget"), int) or not 1000 <= d["token_budget"] <= tb_max:
        errs.append(f"token_budget must be 1000-{tb_max} for {spec}")
    if not isinstance(d.get("max_attempts"), int) or not 1 <= d["max_attempts"] <= 2:
        errs.append("max_attempts must be 1 or 2")
    ctx = d.get("context") or {}
    if not isinstance(ctx, dict):
        errs.append("context must be a mapping (records, l1, l3)")
    else:
        recs = ctx.get("records") or []
        for r in recs:
            rid = r if "/" in str(r) else f"decision/{r}"
            typ, _, name = str(rid).partition("/")
            folder = {"character": "characters", "location": "locations", "system": "systems",
                      "quest": "quests", "decision": "decisions", "asset": "assets"}.get(typ)
            if not folder or not (CREW / "knowledge" / "records" / folder / f"{name}.yaml").exists():
                errs.append(f"context record '{r}' does not exist (create it first)")
    for dec in d.get("decisions") or []:
        if not (CREW / "knowledge" / "records" / "decisions" / f"{dec}.yaml").exists():
            errs.append(f"decision '{dec}' does not exist")
    if spec in ("kc-dialogue-writer",) and d.get("approval_level", 0) < 2:
        errs.append("dialogue and bounty briefs are always approval_level 2 (Isaac approves every line)")
    return errs


def check_result(d: dict) -> list[str]:
    errs = [f"missing field '{f}'" for f in RESULT_REQUIRED if f not in d]
    if errs:
        return errs
    if d["status"] not in RESULT_STATUS:
        errs.append(f"status must be one of {sorted(RESULT_STATUS)}")
    if len(str(d.get("summary", "")).split()) > 25:
        errs.append("summary longer than 25 words")
    if d["status"] == "DEPENDENCY_REQUIRED":
        dep = d.get("dependency_required") or {}
        for f in ("specialist", "reason", "required_input"):
            if not dep.get(f):
                errs.append(f"dependency_required.{f} missing")
    if not isinstance(d.get("usage"), dict):
        errs.append("usage must be a mapping (tokens_in, tokens_out, attempts); write unknown for anything you can't measure")
    return errs


def cmd_check(path: str) -> int:
    errs = check_contract(load(Path(path)))
    for e in errs:
        print(f"  [FAIL] {e}")
    print(f"CONTRACT: {'PASS' if not errs else 'FAIL'} {path}")
    return 1 if errs else 0


def cmd_check_result(path: str) -> int:
    d = load(Path(path))
    errs = check_result(d)
    cid = d.get("contract_id")
    if cid and not (OPEN / f"{cid}.yaml").exists():
        errs.append(f"no open contract {cid}")
    for e in errs:
        print(f"  [FAIL] {e}")
    print(f"RESULT: {'PASS' if not errs else 'FAIL'} {path}")
    return 1 if errs else 0


# ------------------------------------------------------------------ lane
def cmd_lane(sp_name: str, contract: str) -> int:
    import safepoint as sp
    cpath = Path(contract)
    if not cpath.exists():
        cpath = OPEN / f"{contract}.yaml"
    d = load(cpath)
    cid = d["contract_id"]
    allowed = list(d.get("files_allowed") or []) + [f"crew/jobs/results/{cid}.result.yaml"]
    forbidden = list(d.get("files_forbidden") or []) + toolbelts().get("never_allow", [])
    zpath = sp.find_safepoint(sp_name)
    changed, added, deleted = sp.compare(zpath)
    touched = [("changed", k) for k in changed] + [("added", k) for k in added] + [("deleted", k) for k in deleted]
    bad = []
    for how, key in touched:
        if any(glob_match(key, f) for f in forbidden):
            bad.append((how, key, "forbidden"))
        elif not any(glob_match(key, a) for a in allowed):
            bad.append((how, key, "outside files_allowed"))
    print(f"Contract lane · {cid} ({d['specialist']}) · since {zpath.stem}: {len(touched)} file(s) touched")
    for how, key, why in bad:
        print(f"  [OUT OF LANE] {how:<8} {key}  ({why})")
    print("LANE: " + ("PASS" if not bad else f"FAIL ({len(bad)}). Restore: python tools/safepoint.py restore {zpath.stem} --yes"))
    return 1 if bad else 0


# ------------------------------------------------------------------ close / status
def cmd_close(cid: str, verdict: str, measured: int | None = None) -> int:
    verdict = verdict.upper()
    if verdict not in {"ACCEPT", "REWORK", "ESCALATE", "DEPENDENCY"}:
        print("verdict must be ACCEPT, REWORK, ESCALATE or DEPENDENCY")
        return 2
    c, r = OPEN / f"{cid}.yaml", RESULTS / f"{cid}.result.yaml"
    if not c.exists():
        print(f"no open contract {cid}")
        return 1
    cd = load(c)
    rd = load(r) if r.exists() else {}
    dest = DONE / milestone()
    dest.mkdir(parents=True, exist_ok=True)
    shutil.move(str(c), str(dest / c.name))
    if r.exists():
        shutil.move(str(r), str(dest / r.name))
    usage = rd.get("usage") or {}
    TELEMETRY.parent.mkdir(parents=True, exist_ok=True)
    line = {"ts": dt.datetime.now().isoformat(timespec="seconds"), "kind": "contract", "contract_id": cid,
            "ticket": cd.get("ticket"), "lead": cd.get("task_owner"), "specialist": cd.get("specialist"),
            "model_tier": cd.get("model_tier"), "budget": cd.get("token_budget"),
            "tokens_in": usage.get("tokens_in"), "tokens_out": usage.get("tokens_out"),
            "attempts": usage.get("attempts"), "status": rd.get("status", "NO_RESULT"), "verdict": verdict,
            "tokens_measured": measured}
    with TELEMETRY.open("a", encoding="utf-8") as fh:
        fh.write(json.dumps(line) + "\n")
    print(f"CLOSED {cid} {verdict} -> {dest.relative_to(CREW).as_posix()}/")
    return 0


def cmd_status() -> int:
    opened = sorted(OPEN.glob("C-*.yaml"))
    if not opened:
        print("No open contracts.")
        return 0
    print(f"Open contracts ({len(opened)}):")
    for c in opened:
        d = load(c)
        r = RESULTS / f"{c.stem}.result.yaml"
        st = load(r).get("status") if r.exists() else "waiting"
        print(f"  {c.stem}  {d.get('task_owner'):<8} {d.get('specialist'):<22} {st:<20} {str(d.get('objective'))[:60]}")
    return 0


def main(argv):
    if len(argv) >= 4 and argv[1] == "new":
        return cmd_new(argv[2], argv[3])
    if len(argv) >= 3 and argv[1] == "check":
        return cmd_check(argv[2])
    if len(argv) >= 3 and argv[1] == "check-result":
        return cmd_check_result(argv[2])
    if len(argv) >= 4 and argv[1] == "lane":
        return cmd_lane(argv[2], argv[3])
    if len(argv) >= 4 and argv[1] == "close":
        measured = int(argv[argv.index("--tokens") + 1]) if "--tokens" in argv else None
        return cmd_close(argv[2], argv[3], measured)
    if len(argv) >= 2 and argv[1] == "status":
        return cmd_status()
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
