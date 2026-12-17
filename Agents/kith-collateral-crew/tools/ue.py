#!/usr/bin/env python3
"""Build, test and package the Unreal project without an agent reading a single raw log.

  python tools/ue.py build      [--dry-run]   UBT build of <module>Editor (editor must be CLOSED)
  python tools/ue.py test       [--dry-run]   run KithCollateral.* automation tests headless
  python tools/ue.py package    [--dry-run] [--tag M2-GO-r1]   RunUAT BuildCookRun -> <project_root>/Builds/<tag>
  python tools/ue.py smoke      [--dry-run]   headless editor runs tools/ue_smoke.py -> runs/ue_smoke.json

Reads config.md: mode, project_root, module, ue_root (e.g. C:/Program Files/Epic Games/UE_5.8).
Writes runs/<step>_last.log (raw, for humans) and runs/<step>_last.yaml (compressed, for agents),
and prints one line: BUILD: SUCCEEDED / BUILD: FAILED (and TESTS: n/m passed). Emits BUILD_FAILED events.
Standard library only.
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

CREW = Path(__file__).resolve().parent.parent
RUNS = CREW / "runs"
sys.path.insert(0, str(Path(__file__).resolve().parent))
import log_compress  # noqa: E402


def cfg() -> dict:
    out = {}
    p = CREW / "config.md"
    if p.exists():
        for line in p.read_text(encoding="utf-8").splitlines():
            m = re.match(r"^\s*-?\s*`?(\w+)`?\s*:\s*`?([^`#]+?)`?\s*(#.*)?$", line)
            if m:
                out[m.group(1).strip().lower()] = m.group(2).strip()
    return out


def paths(c: dict):
    root = Path(c.get("project_root", "build"))
    root = root if root.is_absolute() else (CREW / root).resolve()
    ups = sorted(root.glob("*.uproject"))
    ue = Path(c.get("ue_root", "")) if c.get("ue_root") else None
    return root, (ups[0] if ups else None), ue


def preflight(c: dict, need_project=True):
    root, uproject, ue = paths(c)
    problems = []
    if c.get("mode", "paper") != "live":
        problems.append("config mode is paper: nothing to build. Set `mode: live` and `project_root` to the UE project.")
    if need_project and not uproject:
        problems.append(f"no .uproject in {root}")
    if not ue:
        problems.append("config.md has no `ue_root:` (e.g. C:/Program Files/Epic Games/UE_5.8)")
    elif not (ue / "Engine").exists():
        problems.append(f"ue_root {ue} has no Engine folder")
    if uproject and '"Modules"' not in uproject.read_text(encoding="utf-8"):
        problems.append(f"{uproject.name} has no Modules entry: the project is Blueprint-only, so there is no C++ to build. "
                        "Add the C++ module first (Tools > New C++ Class in the editor), then retry.")
    return root, uproject, ue, problems


def run(cmd: list[str], log: Path, dry: bool) -> int:
    print("COMMAND: " + " ".join(f'"{x}"' if " " in x else x for x in cmd))
    if dry:
        return 0
    RUNS.mkdir(exist_ok=True)
    with log.open("w", encoding="utf-8", errors="replace") as fh:
        proc = subprocess.run(cmd, stdout=fh, stderr=subprocess.STDOUT)
    return proc.returncode


def summarise(step: str, log: Path, code: int) -> dict:
    text = log.read_text(encoding="utf-8", errors="replace") if log.exists() else ""
    d = log_compress.compress(text)
    if code != 0 and d["status"] != "FAILED":
        d["status"] = "FAILED"
    if code == 0 and d["status"] == "UNKNOWN":
        d["status"] = "SUCCEEDED"
    if step == "smoke":
        sj = RUNS / "ue_smoke.json"
        if sj.exists():
            import json as _j
            sd = _j.loads(sj.read_text(encoding="utf-8"))
            d["status"] = "SUCCEEDED" if sd.get("status") == "PASS" and code == 0 else "FAILED"
            d["smoke"] = {k: len(sd.get(k) or []) for k in ("redirectors", "blueprint_errors", "missing_dependencies")}
        else:
            d["status"] = "FAILED"
            d["root_error"] = d.get("root_error") or "runs/ue_smoke.json was not written (script did not run)"
    if step == "test":
        passed = len(re.findall(r"Result=\{Success\}", text))
        failed_names = re.findall(r"Test Completed\. Result=\{Fail(?:ed)?\} Name=\{([^}]*)\}", text)
        d["tests"] = {"passed": passed, "failed": len(failed_names), "failed_names": failed_names[:20]}
        if failed_names:
            d["status"] = "FAILED"
    (RUNS / f"{step}_last.yaml").write_text(log_compress.to_yaml(
        {k: v for k, v in d.items() if k != "tests"}) + (
        "tests:\n" + "\n".join(f"  {k}: {v}" for k, v in d.get("tests", {}).items()) + "\n" if "tests" in d else ""),
        encoding="utf-8")
    return d


def main() -> int:
    ap = argparse.ArgumentParser(description="Unreal build/test/package wrapper")
    ap.add_argument("step", choices=["build", "test", "package", "smoke"])
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--tag", default="latest")
    a = ap.parse_args()
    c = cfg()
    root, uproject, ue, problems = preflight(c)
    if problems and not a.dry_run:
        for p in problems:
            print(f"  [BLOCKED] {p}")
        print(f"{a.step.upper()}: BLOCKED")
        return 2
    module = c.get("module", "KithCollateral")
    ue = ue or Path("<ue_root>")
    up = str(uproject or root / f"{module}.uproject")
    win = sys.platform.startswith("win")
    if a.step == "build":
        cmd = [str(ue / "Engine/Build/BatchFiles/Build.bat"), f"{module}Editor", "Win64", "Development",
               f"-Project={up}", "-WaitMutex", "-NoHotReloadFromIDE"]
    elif a.step == "test":
        exe = ue / "Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
        cmd = [str(exe), up, "-ExecCmds=Automation RunTests KithCollateral; Quit", "-unattended", "-nullrhi",
               "-nosplash", "-nopause", "-stdout", "-FullStdOutLogOutput"]
    elif a.step == "smoke":
        import os
        os.environ["SD_CREW_DIR"] = str(CREW)
        exe = ue / "Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
        script = (CREW / "tools" / "ue_smoke.py").as_posix()  # forward slashes: UE Python reads \t, \U as escapes
        cmd = [str(exe), up, f"-ExecutePythonScript={script}", "-unattended", "-nullrhi",
               "-nosplash", "-stdout"]
    else:
        out = root / "Builds" / a.tag
        cmd = [str(ue / "Engine/Build/BatchFiles/RunUAT.bat"), "BuildCookRun", f"-project={up}", "-platform=Win64",
               "-clientconfig=Development", "-build", "-cook", "-stage", "-pak", "-archive",
               f"-archivedirectory={out}", "-unattended", "-utf8output"]
    if a.dry_run:
        for p in problems:
            print(f"  [note] {p}")
        run(cmd, RUNS / f"{a.step}_last.log", True)
        print(f"{a.step.upper()}: DRY-RUN")
        return 0
    if not win:
        print("These commands run on Windows only.")
        return 2
    code = run(cmd, RUNS / f"{a.step}_last.log", False)
    d = summarise(a.step, RUNS / f"{a.step}_last.log", code)
    label = {"build": "BUILD", "test": "TESTS", "package": "PACKAGE", "smoke": "UE_SMOKE"}[a.step]
    extra = ""
    if a.step == "test" and "tests" in d:
        extra = f" ({d['tests']['passed']} passed, {d['tests']['failed']} failed)"
    print(f"{label}: {d['status']}{extra} · details: runs/{a.step}_last.yaml")
    if d["status"] == "FAILED":
        try:
            import events
            events.emit("BUILD_FAILED", {"step": a.step, "root_error": (d.get("root_error") or "")[:200]})
        except Exception:
            pass
    return 0 if d["status"] == "SUCCEEDED" else 1


if __name__ == "__main__":
    sys.exit(main())
