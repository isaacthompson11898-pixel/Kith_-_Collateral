#!/usr/bin/env python3
"""Turn a huge UBT / Unreal Editor / automation log into a short YAML an agent can read.

RAW LOG -> parse -> dedupe -> classify -> root error + ~20 relevant lines.

  python tools/log_compress.py runs/build_last.log                 YAML to stdout
  python tools/log_compress.py runs/build_last.log -o runs/build_last.yaml

Output fields: error_class, root_error, affected_file, line, relevant_lines, counts, probable_cause,
recommended_owner, status. An agent never reads the raw log. Standard library only.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

# (class, regex, owner, probable cause) - first match wins per line
PATTERNS = [
    ("crash", re.compile(r"(Fatal error|Assertion failed|Unhandled Exception|EXCEPTION_ACCESS_VIOLATION)", re.I), "tech", "runtime crash; see callstack lines"),
    ("compile", re.compile(r"(?P<file>(?:[A-Za-z]:)?[^:(\n]*?\.(?:h|hpp|cpp|cs))\((?P<line>\d+)[,)].*?\berror\b\s*(?P<code>C\d{4})?:?\s*(?P<msg>.*)", re.I), "tech", "C++ compile error"),
    ("compile", re.compile(r"(?P<file>[^\s:]+\.(?:h|cpp)):(?P<line>\d+):\d+: error: (?P<msg>.*)", re.I), "tech", "C++ compile error (clang)"),
    ("link", re.compile(r"(error LNK\d{4}|unresolved external symbol|undefined reference to)", re.I), "tech", "link error: missing module dependency in Build.cs, missing definition, or missing _API macro"),
    ("uht", re.compile(r"(UnrealHeaderTool|UHT).*error|Error: .*\.h\(\d+\)", re.I), "tech", "reflection (UHT) error: check UCLASS/USTRUCT/UPROPERTY macros and GENERATED_BODY"),
    ("blueprint", re.compile(r"LogBlueprint: Error|Blueprint.*failed to compile|\[Compiler\].*Error", re.I), "tech", "Blueprint compile error"),
    ("asset", re.compile(r"(Failed to load|Missing (?:cached )?shader|can't find file|LogLinker: Warning: .*Failed|LogStreaming: Error)", re.I), "art", "missing or broken asset reference"),
    ("test", re.compile(r"(Test Completed\. Result=\{Fail(?:ed)?\}|LogAutomationController: Error|Automation Test Failed)", re.I), "tech", "automation test failure"),
    ("datatable", re.compile(r"(LogDataTable: (?:Error|Warning)|DataTable.*(?:Error|row))", re.I), "tech", "DataTable import mismatch: run tools/validate.py and tools/build_datatables.py --check"),
    ("generic", re.compile(r"\berror\b[: ]", re.I), "tech", "unclassified error"),
]
WARN = re.compile(r"\bwarning\b", re.I)
SUCCESS = re.compile(r"(Result: Succeeded|BUILD SUCCESSFUL|Total execution time|\*\*\* Build succeeded)", re.I)
FAILED = re.compile(r"(Result: Failed|BUILD FAILED|ExitCode=[1-9]|\*\*\* Build failed)", re.I)
NOISE = re.compile(r"(Shader compile|Building \d+ actions|\[\d+/\d+\] Compile|Waiting for|Using '|Log file:)", re.I)


def compress(text: str, context: int = 3, max_lines: int = 20) -> dict:
    lines = text.splitlines()
    hits, seen = [], set()
    counts = {}
    warnings = 0
    for i, raw in enumerate(lines):
        line = raw.strip()
        if not line or NOISE.search(line):
            continue
        if WARN.search(line) and not re.search(r"\berror\b", line, re.I):
            warnings += 1
            continue
        for cls, rx, owner, cause in PATTERNS:
            m = rx.search(line)
            if m:
                sig = re.sub(r"\d+", "#", line)[:160]  # dedupe repeats that differ only in numbers
                counts[cls] = counts.get(cls, 0) + 1
                if sig not in seen:
                    seen.add(sig)
                    hits.append((i, cls, owner, cause, m))
                break
    status = "FAILED" if (hits or FAILED.search(text)) else ("SUCCEEDED" if SUCCESS.search(text) else "UNKNOWN")
    out = {"status": status, "counts": {**counts, "warnings": warnings}, "unique_errors": len(hits)}
    if not hits:
        out.update(error_class=None, root_error=None, affected_file=None, line=None,
                   relevant_lines=[], probable_cause=None, recommended_owner=None)
        return out
    # root error = first error of the most severe class present (crash > compile > uht > link > ...)
    order = [p[0] for p in PATTERNS]
    i, cls, owner, cause, m = sorted(hits, key=lambda h: (order.index(h[1]), h[0]))[0]
    gd = m.groupdict() if m.re.groupindex else {}
    rel = []
    for j in range(max(0, i - context), min(len(lines), i + context + 1)):
        rel.append(lines[j].rstrip()[:300])
    for h in hits:
        if len(rel) >= max_lines:
            break
        if h[0] != i:
            rel.append(lines[h[0]].strip()[:300])
    out.update(error_class=cls, root_error=lines[i].strip()[:400], affected_file=gd.get("file"),
               line=int(gd["line"]) if gd.get("line") else None, relevant_lines=rel[:max_lines],
               probable_cause=cause, recommended_owner=owner)
    return out


def to_yaml(d: dict) -> str:
    """Tiny YAML writer (stdlib only) for this flat structure."""
    def q(v):
        if v is None:
            return "null"
        if isinstance(v, (int, float)):
            return str(v)
        s = str(v).replace("\\", "\\\\").replace('"', '\\"')
        return f'"{s}"'
    out = []
    for k, v in d.items():
        if isinstance(v, dict):
            out.append(f"{k}:")
            out += [f"  {kk}: {q(vv)}" for kk, vv in v.items()]
        elif isinstance(v, list):
            out.append(f"{k}:" + ("" if v else " []"))
            out += [f"  - {q(x)}" for x in v]
        else:
            out.append(f"{k}: {q(v)}")
    return "\n".join(out) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description="Compress an Unreal/UBT log for an agent")
    ap.add_argument("log")
    ap.add_argument("-o", "--out")
    ap.add_argument("--lines", type=int, default=20)
    a = ap.parse_args()
    text = Path(a.log).read_text(encoding="utf-8", errors="replace")
    y = to_yaml(compress(text, max_lines=a.lines))
    if a.out:
        Path(a.out).write_text(y, encoding="utf-8")
    sys.stdout.write(y)
    return 0


if __name__ == "__main__":
    sys.exit(main())
