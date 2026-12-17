#!/usr/bin/env python3
"""Deterministic milestone gate: everything a script can decide, decided before any agent looks.

  python tools/gate.py --milestone M2        writes reports/M2-gate-checks.md, exit 1 if any FAIL

Checks: validator, knowledge records, DataTables in sync, contracts (none open, none failed),
coverage table in the order, live build + tests (live mode), open Needs, pending approval packages.
The QA Reviewer then judges only what this can't: does the milestone's Done-when hold?
Standard library + PyYAML (for contracts).
"""
from __future__ import annotations

import argparse
import datetime as dt
import re
import subprocess
import sys
from pathlib import Path

CREW = Path(__file__).resolve().parent.parent
PY = sys.executable


def run(args: list[str]) -> tuple[int, str]:
    p = subprocess.run([PY, *args], cwd=CREW, capture_output=True, text=True)
    return p.returncode, (p.stdout + p.stderr)


def last_line(text: str, prefix: str) -> str:
    for line in reversed(text.splitlines()):
        if line.strip().startswith(prefix):
            return line.strip()
    return text.strip().splitlines()[-1] if text.strip() else ""


def cfg() -> dict:
    out = {}
    for line in (CREW / "config.md").read_text(encoding="utf-8").splitlines():
        m = re.match(r"^\s*-?\s*`?(\w+)`?\s*:\s*`?([^`#]+?)`?\s*(#.*)?$", line)
        if m:
            out[m.group(1).lower()] = m.group(2).strip()
    return out


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--milestone", default=cfg().get("milestone", "M1"))
    a = ap.parse_args()
    M = a.milestone
    c = cfg()
    rows = []  # (check, PASS/FAIL/WARN/SKIP, evidence)

    code, out = run(["tools/validate.py", "--milestone", M])
    rows.append(("validator", "PASS" if code == 0 else "FAIL", last_line(out, "SUMMARY")))
    hash_line = out.splitlines()[0] if out else ""
    m = re.search(r"validator ([0-9a-f]{12})", hash_line)
    rows.append(("validator hash", "PASS", m.group(1) if m else "not printed"))

    code, out = run(["tools/kb.py", "check"])
    rows.append(("knowledge records", "PASS" if code == 0 else "FAIL", last_line(out, "KB:")))

    code, out = run(["tools/build_datatables.py", "--check"])
    rows.append(("DataTables match content", "PASS" if code == 0 else "FAIL", last_line(out, "DATATABLES:")))

    # contracts
    try:
        import yaml
        open_c = sorted((CREW / "jobs" / "open").glob("C-*.yaml"))
        bad = []
        for cpath in open_c:
            r = CREW / "jobs" / "results" / f"{cpath.stem}.result.yaml"
            st = yaml.safe_load(r.read_text(encoding="utf-8")).get("status") if r.exists() else "no result"
            bad.append(f"{cpath.stem} {st}")
        rows.append(("contracts all closed", "PASS" if not bad else "FAIL", "; ".join(bad) or "0 open"))
    except ImportError:
        rows.append(("contracts all closed", "SKIP", "PyYAML missing"))

    # order + coverage table
    order = CREW / "orders" / f"{M}.md"
    if not order.exists():
        rows.append(("order exists", "FAIL", f"orders/{M}.md missing"))
    else:
        text = order.read_text(encoding="utf-8")
        cov = re.search(r"^#+\s*Coverage", text, re.M | re.I)
        if not cov:
            rows.append(("coverage table", "FAIL", "no '## Coverage' section in the order"))
        else:
            body = text[cov.end():]
            table = [l for l in body.splitlines() if l.strip().startswith("|")][2:]
            gaps = [l for l in table if not re.search(r"(M\d+-[A-Z]+-\d+|DEFERRED)", l)]
            rows.append(("coverage table", "PASS" if not gaps else "FAIL",
                         f"{len(table)} requirement(s), {len(gaps)} with neither a ticket nor DEFERRED"))

    # live build + tests
    if c.get("mode") == "live":
        for step in ("build", "test"):
            y = CREW / "runs" / f"{step}_last.yaml"
            if not y.exists():
                rows.append((f"live {step}", "FAIL", f"runs/{step}_last.yaml missing: run python tools/ue.py {step}"))
                continue
            t = y.read_text(encoding="utf-8")
            st = re.search(r'^status: "?(\w+)', t, re.M)
            age = dt.datetime.now() - dt.datetime.fromtimestamp(y.stat().st_mtime)
            ok = st and st.group(1) == "SUCCEEDED" and age.total_seconds() < 86400
            rows.append((f"live {step}", "PASS" if ok else "FAIL",
                         f"{st.group(1) if st else '?'}, {int(age.total_seconds() // 3600)} h old"))
    else:
        rows.append(("live build + tests", "SKIP", "paper mode: verdict can only be GO (paper)"))

    # needs + packages
    st = (CREW / "STATUS.md").read_text(encoding="utf-8") if (CREW / "STATUS.md").exists() else ""
    needs = [l.split("|")[1].strip() for l in st.splitlines()
             if re.match(r"^\|\s*N\d+\s*\|", l) and not l.rstrip().rstrip("|").split("|")[-1].strip()]
    rows.append(("open Needs", "WARN" if needs else "PASS", ", ".join(needs) or "none"))
    pend = [p.stem for p in (CREW / "packages").glob("*.md")
            if re.search(r"^Status:\s*PENDING", p.read_text(encoding="utf-8"), re.M | re.I)] if (CREW / "packages").exists() else []
    rows.append(("approval packages", "WARN" if pend else "PASS", ", ".join(pend) or "none pending"))

    fails = sum(1 for r in rows if r[1] == "FAIL")
    verdict_hint = "checks FAIL: NO-GO" if fails else ("checks PASS: GO (live) possible" if c.get("mode") == "live"
                                                       else "checks PASS: at most GO (paper)")
    md = [f"# Gate checks · {M} · {dt.datetime.now():%Y-%m-%d %H:%M} · mode: {c.get('mode', 'paper')}",
          "Written by `tools/gate.py`. The QA Reviewer judges the rest.", "",
          "| Check | Result | Evidence |", "| --- | --- | --- |"]
    md += [f"| {n} | {r} | {e.replace('|', '/')} |" for n, r, e in rows]
    md += ["", f"**{verdict_hint}** ({fails} fail)"]
    out_path = CREW / "reports" / f"{M}-gate-checks.md"
    out_path.parent.mkdir(exist_ok=True)
    out_path.write_text("\n".join(md) + "\n", encoding="utf-8")
    print("\n".join(md))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
