#!/usr/bin/env python3
"""Write DIRECTOR.md: what Isaac needs to see, in under a minute. Rebuilt at the end of every run.

  python tools/director_brief.py

Sections: build state · gate · awaiting you (packages, Needs) · in progress · blocked · failed · tokens.
Everything comes from files the tools and agents already write; no agent prose. Needs PyYAML.
"""
from __future__ import annotations

import datetime as dt
import json
import re
import sys
from pathlib import Path

try:
    import yaml
except ImportError:  # pragma: no cover
    sys.exit("PyYAML is missing. Run:  python -m pip install --user pyyaml")

CREW = Path(__file__).resolve().parent.parent


def cfg() -> dict:
    out = {}
    for line in (CREW / "config.md").read_text(encoding="utf-8").splitlines():
        m = re.match(r"^\s*-?\s*`?(\w+)`?\s*:\s*`?([^`#]+?)`?\s*(#.*)?$", line)
        if m:
            out[m.group(1).lower()] = m.group(2).strip()
    return out


def status_needs():
    st = CREW / "STATUS.md"
    out = []
    if st.exists():
        for line in st.read_text(encoding="utf-8").splitlines():
            cells = [x.strip() for x in line.strip().strip("|").split("|")]
            if len(cells) >= 6 and re.fullmatch(r"N\d+", cells[0]) and not cells[-1]:
                out.append((cells[0], cells[4][:70]))
    return out


def due_dates():
    p = CREW / "STATUS.md"
    t = p.read_text(encoding="utf-8") if p.exists() else ""
    return dict(re.findall(r"^\|\s*(M\d|Freeze|Submit)[^|]*\|\s*([^|]+?)\s*\|", t, re.M))


def yaml_status(p: Path) -> str:
    if not p.exists():
        return "missing"
    m = re.search(r'^status: "?(\w+)', p.read_text(encoding="utf-8"), re.M)
    return m.group(1) if m else "?"


def main() -> int:
    c = cfg()
    M = c.get("milestone", "?")
    now = dt.datetime.now()
    due = due_dates().get(M, "?")
    lines = [f"# Director brief · {now:%a %d %b, %H:%M} · {M} (due {due}) · mode: {c.get('mode', 'paper')}", ""]

    # build state
    if c.get("mode") == "live":
        b, t = yaml_status(CREW / "runs/build_last.yaml"), yaml_status(CREW / "runs/test_last.yaml")
        lines.append(f"BUILD   {b} · tests {t} · details runs/build_last.yaml, runs/test_last.yaml")
    else:
        lines.append("BUILD   paper mode: nothing compiled or played yet")
    tags = sorted((Path(c.get("project_root", "build")) if Path(c.get("project_root", "build")).is_absolute()
                   else CREW / c.get("project_root", "build")).glob("Builds/*"))
    lines.append(f"PLAYABLE {tags[-1].name if tags else 'none yet'}")
    gc = CREW / "reports" / f"{M}-gate-checks.md"
    gl = re.search(r"^\*\*(.+?)\*\*", gc.read_text(encoding="utf-8"), re.M) if gc.exists() else None
    lines.append(f"GATE    {gl.group(1) if gl else 'not run yet'}")
    lines.append("")

    # awaiting Isaac
    pend = []
    for p in sorted((CREW / "packages").glob("*.md")) if (CREW / "packages").exists() else []:
        t = p.read_text(encoding="utf-8")
        if re.search(r"^Status:\s*PENDING", t, re.M | re.I):
            title = (re.search(r"^#+\s*(.+)$", t, re.M) or [None, p.stem])[1]
            tier = (re.search(r"Tier:?\s*(\d)", t) or [None, "?"])[1]
            rec = (re.search(r"Recommendation:?\s*(?:#+\s*Recommendation\s*)?\n*\s*([A-Za-z]+)", t) or
                   re.search(r"#+\s*Recommendation\s*\n+\s*([A-Za-z]+)", t) or [None, "-"])[1]
            pend.append(f"  {p.stem:<12} {title[:48]:<48} Tier {tier}  {rec}")
    needs = status_needs()
    lines.append(f"AWAITING YOU ({len(pend) + len(needs)})")
    lines += pend or []
    lines += [f"  {n:<12} {w}" for n, w in needs]
    lines.append("")

    # contracts
    groups = {"IN PROGRESS": [], "BLOCKED": [], "FAILED": []}
    for cpath in sorted((CREW / "jobs" / "open").glob("C-*.yaml")):
        d = yaml.safe_load(cpath.read_text(encoding="utf-8")) or {}
        r = CREW / "jobs" / "results" / f"{cpath.stem}.result.yaml"
        rs = yaml.safe_load(r.read_text(encoding="utf-8")) if r.exists() else {}
        st = (rs or {}).get("status", "WORKING")
        row = f"  {cpath.stem:<12} {str(d.get('objective'))[:44]:<44} {d.get('task_owner')} · {d.get('specialist')}"
        if st in ("BLOCKED", "DEPENDENCY_REQUIRED"):
            groups["BLOCKED"].append(row + f"  ({str((rs or {}).get('issues') or (rs or {}).get('dependency_required'))[:50]})")
        elif st == "FAILED":
            groups["FAILED"].append(row)
        else:
            groups["IN PROGRESS"].append(row + f"  [{st}]")
    for k, v in groups.items():
        lines.append(f"{k} ({len(v)})")
        lines += v
        lines.append("")

    # tokens today
    tel = CREW / "telemetry" / "usage.jsonl"
    today = now.strftime("%Y-%m-%d")
    total, worst = 0, None
    if tel.exists():
        for l in tel.read_text(encoding="utf-8").splitlines():
            try:
                e = json.loads(l)
            except json.JSONDecodeError:
                continue
            if not str(e.get("ts", "")).startswith(today):
                continue
            if isinstance(e.get("tokens_measured"), int):
                n = e["tokens_measured"]  # the agent call's real count beats any self-report
            elif isinstance(e.get("tokens_in"), int):
                n = (e.get("tokens_in") or 0) + (e.get("tokens_out") or 0)
            else:
                n = 0
            total += n
            if not worst or n > worst[1]:
                worst = (e.get("contract_id") or e.get("role") or "?", n)
    lines.append(f"TOKENS today: {total:,} measured" + (f" · largest: {worst[0]} ({worst[1]:,})" if worst else ""))
    lines.append("")
    lines.append("Approve with: \"approve P-…\" · decide a Need with: \"N4: <your answer>\" · details live in the files named above.")
    (CREW / "DIRECTOR.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))
    return 0


if __name__ == "__main__":
    sys.exit(main())
