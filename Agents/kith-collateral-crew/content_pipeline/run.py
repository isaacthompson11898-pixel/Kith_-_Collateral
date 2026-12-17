#!/usr/bin/env python3
"""Kith & Collateral production content pipeline.

Purpose
-------
- Retrieve relevant GDD/schema/current-content context (local RAG).
- Draft content through Claude Code CLI using structured JSON output.
- Critique lore/tone consistency, revise once if needed, then validate schema.
- Stage every run with auditable Assignment #04 evidence.
- Promote approved rows into new generated content files without overwriting existing rows.

This script deliberately does NOT edit existing content automatically.
Python dependencies: standard library only. Model dependency for `run`/`art`: Claude Code CLI.
"""
from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import math
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import textwrap
from collections import Counter
from pathlib import Path
from typing import Any, Dict, Iterable, List, Optional, Sequence, Tuple

HERE = Path(__file__).resolve().parent
CREW = HERE.parent
CONFIG_PATH = HERE / "pipeline_config.json"
PACKS_PATH = HERE / "packs.json"
GENERATOR_PROMPT_PATH = HERE / "prompts" / "generator.txt"
CRITIC_PROMPT_PATH = HERE / "prompts" / "critic.txt"
SCHEMA_PATH = CREW / "contracts" / "content.schema.json"

STOPWORDS = {
    "a", "an", "and", "are", "as", "at", "be", "by", "for", "from", "has", "have", "he",
    "her", "his", "i", "in", "is", "it", "its", "of", "on", "or", "she", "that", "the", "their",
    "them", "they", "this", "to", "was", "we", "with", "you", "your", "only", "one", "two", "not",
}
MILESTONE_ORDER = {"M0": 0, "M1": 1, "M2": 2, "M3": 3, "M4": 4, "FREEZE": 5, "SUBMIT": 6}


class PipelineError(RuntimeError):
    pass


def load_json(path: Path) -> Dict[str, Any]:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError as e:
        raise PipelineError(f"Missing required file: {path}") from e
    except json.JSONDecodeError as e:
        raise PipelineError(f"Invalid JSON in {path}: {e}") from e


def save_json(path: Path, data: Any) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def load_config() -> Dict[str, Any]:
    return load_json(CONFIG_PATH)


def load_packs() -> Dict[str, Any]:
    return load_json(PACKS_PATH)


def parse_crew_config() -> Dict[str, str]:
    out: Dict[str, str] = {}
    p = CREW / "config.md"
    if not p.exists():
        return out
    for line in p.read_text(encoding="utf-8").splitlines():
        m = re.match(r"^\s*-?\s*`?(\w+)`?\s*:\s*`?([^`#]+?)`?\s*(?:#.*)?$", line)
        if m:
            out[m.group(1).strip().lower()] = m.group(2).strip()
    return out


def project_root() -> Path:
    cfg = parse_crew_config()
    root = Path(cfg.get("project_root", "build"))
    return root if root.is_absolute() else (CREW / root).resolve()


def current_milestone() -> str:
    return parse_crew_config().get("milestone", "M1").upper()


def relative(path: Path) -> str:
    try:
        return str(path.resolve().relative_to(CREW.resolve())).replace("\\", "/")
    except Exception:
        return str(path)


def now_run_id(label: str) -> str:
    stamp = dt.datetime.now().strftime("%Y%m%d-%H%M%S")
    clean = re.sub(r"[^a-zA-Z0-9_-]+", "-", label).strip("-").lower()
    return f"{stamp}_{clean}"


def run_dir(run_id: str) -> Path:
    cfg = load_config()
    base = CREW / cfg.get("runs_dir", "content_pipeline/runs")
    return base / run_id


def tokenize(text: str) -> List[str]:
    toks = re.findall(r"[a-z0-9_'-]+", text.lower())
    return [t for t in toks if len(t) > 1 and t not in STOPWORDS]


def chunk_markdown(path: Path, authority: float) -> List[Dict[str, Any]]:
    text = path.read_text(encoding="utf-8", errors="ignore")
    lines = text.splitlines()
    chunks: List[Dict[str, Any]] = []
    heading = path.name
    buf: List[str] = []
    start = 1

    def flush(end_line: int) -> None:
        nonlocal buf, start
        body = "\n".join(buf).strip()
        if not body:
            buf = []
            return
        # Split large heading sections into paragraph-ish blocks while preserving line range approximately.
        if len(body) <= 2200:
            chunks.append({
                "source": relative(path), "heading": heading, "start_line": start,
                "end_line": end_line, "text": body, "authority": authority,
            })
        else:
            parts = re.split(r"\n\s*\n", body)
            cursor = start
            local: List[str] = []
            local_len = 0
            local_start = cursor
            for part in parts:
                plen = len(part)
                if local and local_len + plen > 1800:
                    chunks.append({
                        "source": relative(path), "heading": heading, "start_line": local_start,
                        "end_line": min(end_line, cursor), "text": "\n\n".join(local), "authority": authority,
                    })
                    local, local_len, local_start = [], 0, cursor
                local.append(part)
                local_len += plen
                cursor += max(1, part.count("\n") + 2)
            if local:
                chunks.append({
                    "source": relative(path), "heading": heading, "start_line": local_start,
                    "end_line": end_line, "text": "\n\n".join(local), "authority": authority,
                })
        buf = []

    for idx, line in enumerate(lines, start=1):
        if re.match(r"^#{1,6}\s+", line):
            flush(idx - 1)
            heading = re.sub(r"^#{1,6}\s+", "", line).strip()
            start = idx
            buf = [line]
        else:
            if not buf:
                start = idx
            buf.append(line)
    flush(len(lines))
    return chunks


def chunk_existing_content(path: Path) -> List[Dict[str, Any]]:
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except Exception:
        return []
    chunks = []
    for key, value in data.items():
        if key == "schema_version" or not isinstance(value, list):
            continue
        for i, row in enumerate(value):
            if not isinstance(row, dict):
                continue
            rid = next((str(v) for k, v in row.items() if k.endswith("_id") and v), f"row_{i}")
            chunks.append({
                "source": relative(path), "heading": f"existing content: {rid}", "start_line": 1,
                "end_line": 1, "text": json.dumps(row, ensure_ascii=False), "authority": 0.7,
            })
    return chunks


def knowledge_chunks() -> List[Dict[str, Any]]:
    cfg = load_config()
    chunks: List[Dict[str, Any]] = []
    authority_map = {
        "gdd/MASTER_GDD.md": 4.0,
        "gdd/GDD_Writer.md": 3.5,
        "gdd/GDD_Mechanic.md": 3.5,
        "gdd/GDD_Integrator.md": 3.0,
        "contracts/SCHEMA.md": 3.5,
    }
    seen: set[Path] = set()
    for rel in cfg.get("knowledge_sources", []):
        p = (CREW / rel).resolve()
        if p.exists() and p.suffix.lower() in {".md", ".txt"}:
            chunks.extend(chunk_markdown(p, authority_map.get(rel, 2.0)))
            seen.add(p)
    for pattern in cfg.get("knowledge_globs", []):
        for p in CREW.glob(pattern):
            p = p.resolve()
            if p in seen or not p.is_file() or p.suffix.lower() not in {".md", ".txt"}:
                continue
            chunks.extend(chunk_markdown(p, 1.3))
            seen.add(p)
    root = project_root()
    for p in sorted((root / "Docs" / "Content").glob("*.json")):
        chunks.extend(chunk_existing_content(p))
    return chunks


def retrieve(query: str, chunks: List[Dict[str, Any]], top_k: int) -> List[Dict[str, Any]]:
    q = Counter(tokenize(query))
    if not q:
        return []
    scored: List[Tuple[float, Dict[str, Any]]] = []
    for ch in chunks:
        toks = tokenize(ch["heading"] + "\n" + ch["text"])
        if not toks:
            continue
        tf = Counter(toks)
        overlap = 0.0
        for term, qn in q.items():
            if tf[term]:
                overlap += (1.0 + math.log(tf[term])) * (1.0 + 0.2 * qn)
        if overlap <= 0:
            continue
        heading_tokens = set(tokenize(ch["heading"]))
        heading_boost = 1.0 + 0.18 * len(set(q) & heading_tokens)
        length_norm = 1.0 / (1.0 + 0.018 * max(0, len(toks) - 80))
        score = overlap * heading_boost * length_norm * float(ch.get("authority", 1.0))
        out = dict(ch)
        out["score"] = round(score, 4)
        scored.append((score, out))
    scored.sort(key=lambda x: x[0], reverse=True)
    return [x[1] for x in scored[:top_k]]


PINNED_HEADINGS = re.compile(r"pillar|tone|voice device|roster", re.I)


def pinned_chunks(task: Dict[str, Any], chunks: List[Dict[str, Any]]) -> List[Dict[str, Any]]:
    """Context that is ALWAYS sent, whatever the retriever scores: the Writer GDD's pillars,
    tone, voice device and roster, plus this NPC's existing lines (so voices stay consistent
    between runs)."""
    cfg = load_config()
    out = [c for c in chunks if c["source"].endswith("GDD_Writer.md") and PINNED_HEADINGS.search(c["heading"])]
    npc = task.get("npc_id")
    if npc:
        same = [c for c in chunks if c["heading"].startswith("existing content:") and f'"npc_id": "{npc}"' in c["text"]]
        out += same[: int(cfg.get("max_existing_npc_lines", 8))]
    return out


def merge_context(*groups: List[Dict[str, Any]]) -> List[Dict[str, Any]]:
    seen, out = set(), []
    for g in groups:
        for c in g:
            k = (c["source"], c["start_line"], c["heading"], c["text"][:80])
            if k not in seen:
                seen.add(k)
                out.append(c)
    return out


def open_needs() -> List[Dict[str, str]]:
    """Open decision rows from STATUS.md (Needs table rows with an empty Closed cell)."""
    p = CREW / "STATUS.md"
    if not p.exists():
        return []
    out = []
    for line in p.read_text(encoding="utf-8").splitlines():
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) >= 6 and re.fullmatch(r"N\d+", cells[0]) and not cells[-1]:
            out.append({"id": cells[0], "what": cells[4]})
    return out


def needs_for_task(task: Dict[str, Any], needs: List[Dict[str, str]]) -> List[Dict[str, str]]:
    names = {str(task.get(k) or "").lower() for k in ("npc_id", "from_hub", "to_hub")} - {""}
    names |= {n.replace("_", " ") for n in names}
    return [n for n in needs if any(re.search(r"\b" + re.escape(x) + r"\b", n["what"].lower()) for x in names)]


def needs_block(needs: List[Dict[str, str]]) -> str:
    if not needs:
        return "None."
    return "\n".join(f"- {n['id']}: {n['what']}" for n in needs)


def load_project_schema() -> Dict[str, Any]:
    schema = load_json(SCHEMA_PATH)
    for k in ("schema_version", "files", "npc_ids", "hub_ids"):
        if k not in schema:
            raise PipelineError(f"Project content schema missing key: {k}")
    return schema


def kind_to_schema_keys(kind: str) -> List[str]:
    if kind == "dialogue":
        return ["dialogue.json"]
    if kind == "letter":
        return ["letters.json"]
    if kind == "contract":
        return ["contracts.json"]
    if kind == "letter_contract":
        return ["letters.json", "contracts.json"]
    if kind == "all":
        return ["letters.json", "contracts.json", "dialogue.json"]
    raise PipelineError(f"Unsupported content kind: {kind}")


def nullable(ftype: str) -> bool:
    return ftype.endswith("?")


def base_type(ftype: str) -> str:
    return ftype[:-1] if nullable(ftype) else ftype


def json_schema_for_field(ftype: str, project_schema: Dict[str, Any]) -> Dict[str, Any]:
    base = base_type(ftype)
    if base in ("string", "text", "flag_id"):
        sch: Dict[str, Any] = {"type": "string"}
    elif base == "npc_id":
        sch = {"type": "string", "enum": project_schema["npc_ids"]}
    elif base == "hub_id":
        sch = {"type": "string", "enum": project_schema["hub_ids"]}
    elif base == "bool":
        sch = {"type": "boolean"}
    elif base == "int":
        sch = {"type": "integer"}
    elif base == "number":
        sch = {"type": "number"}
    elif base.startswith("enum:"):
        sch = {"type": "string", "enum": base[5:].split("|")}
    else:
        sch = {"type": "string"}
    if nullable(ftype):
        return {"anyOf": [sch, {"type": "null"}]}
    return sch


def row_json_schema(file_key: str, project_schema: Dict[str, Any]) -> Dict[str, Any]:
    spec = project_schema["files"][file_key]
    props = {name: json_schema_for_field(ftype, project_schema) for name, ftype in spec["fields"].items()}
    return {"type": "object", "properties": props, "required": list(props), "additionalProperties": False}


def generation_output_schema(kind: str, project_schema: Dict[str, Any], max_rows: int) -> Dict[str, Any]:
    keys = kind_to_schema_keys(kind)
    props: Dict[str, Any] = {
        "status": {"type": "string", "enum": ["GENERATED", "BLOCKED"]},
        "block_reason": {"anyOf": [{"type": "string"}, {"type": "null"}]},
        "notes": {"type": "string"},
    }
    required = ["status", "block_reason", "notes"]
    for key in keys:
        name = Path(key).stem
        props[name] = {
            "type": "array", "minItems": 0, "maxItems": max_rows,
            "items": row_json_schema(key, project_schema),
        }
        required.append(name)
    return {"type": "object", "properties": props, "required": required, "additionalProperties": False}


def critic_output_schema() -> Dict[str, Any]:
    return {
        "type": "object",
        "properties": {
            "verdict": {"type": "string", "enum": ["PASS", "FAIL"]},
            "issues": {
                "type": "array",
                "items": {
                    "type": "object",
                    "properties": {
                        "category": {"type": "string"},
                        "row_id": {"type": "string"},
                        "message": {"type": "string"},
                        "supporting_rule": {"type": "string"},
                    },
                    "required": ["category", "row_id", "message", "supporting_rule"],
                    "additionalProperties": False,
                },
            },
        },
        "required": ["verdict", "issues"],
        "additionalProperties": False,
    }


def art_output_schema() -> Dict[str, Any]:
    return {
        "type": "object",
        "properties": {
            "prompt_name": {"type": "string"},
            "prompt_text": {"type": "string"},
            "must_keep": {"type": "array", "items": {"type": "string"}},
            "avoid": {"type": "array", "items": {"type": "string"}},
            "source_notes": {"type": "array", "items": {"type": "string"}},
        },
        "required": ["prompt_name", "prompt_text", "must_keep", "avoid", "source_notes"],
        "additionalProperties": False,
    }


def parse_claude_json(stdout: str) -> Dict[str, Any]:
    stdout = stdout.strip()
    if not stdout:
        raise PipelineError("Claude returned no output")
    try:
        data = json.loads(stdout)
    except json.JSONDecodeError:
        # Conservative fallback: locate one top-level JSON object only.
        m = re.search(r"\{.*\}", stdout, re.S)
        if not m:
            raise PipelineError("Claude output was not JSON")
        data = json.loads(m.group(0))
    if isinstance(data, dict) and "structured_output" in data and isinstance(data["structured_output"], dict):
        return data["structured_output"]
    # Some CLI versions place the structured value under result.
    if isinstance(data, dict) and isinstance(data.get("result"), dict):
        result = data["result"]
        if isinstance(result.get("structured_output"), dict):
            return result["structured_output"]
    if not isinstance(data, dict):
        raise PipelineError("Claude structured output was not an object")
    return data


def resolve_claude_exe() -> Optional[str]:
    """Full path to the Claude Code CLI. shutil.which honours PATHEXT, so `claude.cmd`
    (npm install on Windows) is found and launched by full path."""
    cfg = load_config()
    exe = os.environ.get("SD_CONTENT_CLAUDE", cfg.get("claude_command", "claude"))
    return shutil.which(exe)


def bare_mode_on() -> bool:
    """--bare only accepts ANTHROPIC_API_KEY (it ignores a Pro/Max login).
    "auto" (default) = bare only when an API key is set, else use the normal login."""
    setting = load_config().get("use_bare_mode", "auto")
    if setting == "auto":
        return bool(os.environ.get("ANTHROPIC_API_KEY"))
    return bool(setting)


def model_for(role: str) -> str:
    cfg = load_config()
    if role.startswith("critic"):
        return str(cfg.get("critic_model") or cfg.get("model", "sonnet"))
    return str(cfg.get("model", "sonnet"))


def log_usage(role: str, stdout: str) -> None:
    """Append measured token usage from `claude -p --output-format json` to telemetry/usage.jsonl."""
    try:
        data = json.loads(stdout)
        u = data.get("usage") or {}
        tin = sum(int(u.get(k) or 0) for k in ("input_tokens", "cache_read_input_tokens", "cache_creation_input_tokens"))
        line = {"ts": dt.datetime.now().isoformat(timespec="seconds"), "kind": "pipeline", "role": role,
                "model": model_for(role), "tokens_in": tin, "tokens_out": int(u.get("output_tokens") or 0),
                "cost_usd": data.get("total_cost_usd")}
        tel = CREW / "telemetry" / "usage.jsonl"
        tel.parent.mkdir(parents=True, exist_ok=True)
        with tel.open("a", encoding="utf-8") as fh:
            fh.write(json.dumps(line) + "\n")
    except Exception:
        pass  # telemetry must never break a run


def emit_event(kind: str, data: Dict[str, Any]) -> None:
    try:
        sys.path.insert(0, str(CREW / "tools"))
        import events  # type: ignore
        events.emit(kind, data)
    except Exception:
        pass


def call_claude(prompt: str, output_schema: Dict[str, Any], role: str) -> Dict[str, Any]:
    cfg = load_config()
    exe = resolve_claude_exe()
    if not exe:
        raise PipelineError(
            "Claude Code CLI was not found. Install/authenticate Claude Code, then run `python content_pipeline/run.py doctor`."
        )
    cmd = [exe]
    if bare_mode_on():
        cmd.append("--bare")
    cmd += [
        "-p",
        "--tools", "",
        "--model", model_for(role),
        "--output-format", "json",
        "--json-schema", json.dumps(output_schema, separators=(",", ":")),
        f"Read the full task/context from stdin and perform the {role} stage. Return the requested structured output only.",
    ]
    # Run from an empty temp folder so the crew's CLAUDE.md (orchestrator rules) is never
    # loaded into the writer/critic. All context they need is in the prompt.
    with tempfile.TemporaryDirectory(prefix="sd_pipeline_") as neutral_cwd:
        try:
            proc = subprocess.run(
                cmd,
                cwd=neutral_cwd,
                input=prompt,
                text=True,
                encoding="utf-8",
                errors="replace",
                capture_output=True,
                timeout=int(cfg.get("call_timeout_seconds", 600)),
            )
        except subprocess.TimeoutExpired:
            raise PipelineError(f"Claude {role} call timed out after {cfg.get('call_timeout_seconds', 600)}s")
    log_usage(role, proc.stdout)
    if proc.returncode != 0:
        err = (proc.stderr or proc.stdout).strip()
        hint = ""
        if "auth" in err.lower() or "api key" in err.lower() or "login" in err.lower():
            hint = (" — login problem. Run `claude` once and sign in, or set ANTHROPIC_API_KEY. "
                    "Note: use_bare_mode=true needs an API key; leave it on \"auto\" to use your normal login.")
        raise PipelineError(f"Claude {role} call failed (exit {proc.returncode}): {err[:1500]}{hint}")
    return parse_claude_json(proc.stdout)


def stage_context(task: Dict[str, Any], retrieved: List[Dict[str, Any]]) -> str:
    lines = []
    for i, ch in enumerate(retrieved, start=1):
        lines.append(
            f"[SOURCE {i}] {ch['source']} lines {ch['start_line']}-{ch['end_line']} | {ch['heading']} | score={ch.get('score', 'pinned')}\n{ch['text']}"
        )
    return "\n\n".join(lines)


def id_prefix(task: Dict[str, Any]) -> str:
    raw = task["id"].replace(".", "_").replace("-", "_")
    raw = re.sub(r"[^a-zA-Z0-9_]+", "_", raw).strip("_").lower()
    return raw[:64]


def build_generation_prompt(task: Dict[str, Any], retrieved: List[Dict[str, Any]], project_schema: Dict[str, Any], revision: Optional[Dict[str, Any]] = None, issues: Optional[List[Dict[str, Any]]] = None, needs: Optional[List[Dict[str, str]]] = None) -> str:
    return _build_generation_prompt(task, retrieved, project_schema, revision, issues) + f"""
OPEN DECISIONS (unconfirmed by Isaac — do NOT treat as fact)
{needs_block(needs or [])}
If any line depends on one of these, keep it to the most conservative reading the GDD supports and, for dialogue, set provisional to true.
"""


def _build_generation_prompt(task: Dict[str, Any], retrieved: List[Dict[str, Any]], project_schema: Dict[str, Any], revision: Optional[Dict[str, Any]] = None, issues: Optional[List[Dict[str, Any]]] = None) -> str:
    base = GENERATOR_PROMPT_PATH.read_text(encoding="utf-8")
    schema_bits = {k: project_schema["files"][k] for k in kind_to_schema_keys(task["kind"])}
    extra = ""
    if revision is not None:
        extra = (
            "\n\nREVISION MODE\nThe first draft failed the critic. Correct the issues without adding new unsupported facts.\n"
            f"FIRST DRAFT:\n{json.dumps(revision, indent=2, ensure_ascii=False)}\n"
            f"CRITIC ISSUES:\n{json.dumps(issues or [], indent=2, ensure_ascii=False)}\n"
        )
    return f"""{base}

TASK
Task id: {task['id']}
Kind: {task['kind']}
NPC: {task.get('npc_id')}
Beat: {task.get('beat')}
Description: {task['description']}
ID PREFIX: {id_prefix(task)}
From hub: {task.get('from_hub')}
To hub: {task.get('to_hub')}

CURRENT CONTENT SCHEMA FOR THIS TASK
{json.dumps(schema_bits, indent=2, ensure_ascii=False)}

RETRIEVED CONTEXT
{stage_context(task, retrieved)}
{extra}
"""


def critic_context(task: Dict[str, Any], draft: Dict[str, Any], chunks: List[Dict[str, Any]], pinned: List[Dict[str, Any]]) -> List[Dict[str, Any]]:
    """The critic does its OWN retrieval, keyed on what the draft actually says, so it can
    catch facts the writer's retrieval never surfaced. Pinned core context is always added."""
    cfg = load_config()
    texts = []
    for key in ("letters", "contracts", "dialogue"):
        for row in draft.get(key, []) or []:
            if isinstance(row, dict):
                texts += [str(v) for k, v in row.items() if k.endswith("_text") and v]
    query = " ".join([str(task.get("npc_id") or ""), str(task.get("beat") or ""), task.get("description", "")] + texts)
    own = retrieve(query, chunks, int(cfg.get("top_k", 6)))
    return merge_context(pinned, own)


def build_critic_prompt(task: Dict[str, Any], retrieved: List[Dict[str, Any]], draft: Dict[str, Any], needs: Optional[List[Dict[str, str]]] = None) -> str:
    base = CRITIC_PROMPT_PATH.read_text(encoding="utf-8")
    return f"""{base}

TASK
{json.dumps(task, indent=2, ensure_ascii=False)}

RETRIEVED CONTEXT (your own retrieval + pinned core rules + this NPC's existing lines)
{stage_context(task, retrieved)}

OPEN DECISIONS (unconfirmed by Isaac)
{needs_block(needs or [])}
FAIL any row that states one of these as settled fact, and any dialogue row that depends on one without provisional=true.
FAIL if the NPC's voice drifts from their existing lines above.

DRAFT TO REVIEW
{json.dumps(draft, indent=2, ensure_ascii=False)}
"""


def existing_flags(rows: Dict[str, List[Dict[str, Any]]]) -> Dict[str, str]:
    """flag -> row id, for every flag set by existing content (any *flag_id field that is not requires_*)."""
    out: Dict[str, str] = {}
    for bucket, rs in rows.items():
        for r in rs:
            for k, v in r.items():
                if k.endswith("flag_id") and not k.startswith("requires") and v:
                    out[str(v)] = str(next((r[x] for x in r if x.endswith("_id") and x != k), "?"))
    return out


def content_rule_errors(task: Dict[str, Any], draft: Dict[str, Any], project_schema: Dict[str, Any],
                        existing: Dict[str, List[Dict[str, Any]]], needs: List[Dict[str, str]]) -> List[str]:
    """Deterministic drift checks the model can't talk its way past."""
    errs: List[str] = []
    if draft.get("status") != "GENERATED":
        return errs
    have_flags = existing_flags(existing)
    new_flags: Dict[str, str] = {}
    all_line_ids = {r.get("line_id") for r in existing.get("dialogue", [])}
    all_letter_ids = {r.get("letter_id") for r in existing.get("letters", [])}
    for key in kind_to_schema_keys(task["kind"]):
        bucket = Path(key).stem
        for row in draft.get(bucket, []) or []:
            if isinstance(row, dict):
                if bucket == "dialogue":
                    all_line_ids.add(row.get("line_id"))
                if bucket == "letters":
                    all_letter_ids.add(row.get("letter_id"))
                for k, v in row.items():
                    if k.endswith("flag_id") and not k.startswith("requires") and v:
                        if v in have_flags:
                            errs.append(f"{row.get(project_schema['files'][key]['id_field'])}: flag {v} is already set by existing row {have_flags[v]}")
                        new_flags[v] = row.get(project_schema["files"][key]["id_field"])
    task_needs = needs_for_task(task, needs)
    for key in kind_to_schema_keys(task["kind"]):
        bucket = Path(key).stem
        spec = project_schema["files"][key]
        for row in draft.get(bucket, []) or []:
            if not isinstance(row, dict):
                continue
            rid = row.get(spec["id_field"])
            for fname, ftype in spec["fields"].items():
                v = row.get(fname)
                if base_type(ftype) == "text" and isinstance(v, str):
                    if re.search(r"\d", v):
                        errs.append(f"{rid}: {fname} contains a number; numbers belong in DA_Tuning, not text")
                    if "{player_name}" in v and not task.get("allow_player_name"):
                        errs.append(f"{rid}: {fname} uses {{player_name}} but this task has no supported bond")
            req = row.get("requires_flag_id")
            if req and req not in have_flags and req not in new_flags:
                errs.append(f"{rid}: requires_flag_id {req} is never set by any content")
            nxt = row.get("next_line_id")
            if nxt and nxt not in all_line_ids:
                errs.append(f"{rid}: next_line_id {nxt} points at a line that doesn't exist")
            lid = row.get("letter_id") if bucket == "contracts" else None
            if lid and lid not in all_letter_ids:
                errs.append(f"{rid}: letter_id {lid} points at a letter that doesn't exist")
            if bucket == "dialogue" and task_needs and row.get("provisional") is not True:
                errs.append(f"{rid}: depends on open decision(s) {', '.join(n['id'] for n in task_needs)} so provisional must be true")
    return errs


def expected_id_fields(kind: str, project_schema: Dict[str, Any]) -> Dict[str, str]:
    return {Path(k).stem: project_schema["files"][k]["id_field"] for k in kind_to_schema_keys(kind)}


def type_ok(value: Any, spec: str, schema: Dict[str, Any]) -> bool:
    is_null = nullable(spec)
    base = base_type(spec)
    if value is None:
        return is_null
    if base in ("string", "text"):
        return isinstance(value, str) and bool(value.strip())
    if base == "flag_id":
        return isinstance(value, str) and re.fullmatch(r"[a-z_]+\.[a-z0-9_]+", value) is not None
    if base == "npc_id":
        return value in schema["npc_ids"]
    if base == "hub_id":
        return value in schema["hub_ids"]
    if base == "bool":
        return isinstance(value, bool)
    if base == "int":
        return isinstance(value, int) and not isinstance(value, bool)
    if base == "number":
        return isinstance(value, (int, float)) and not isinstance(value, bool)
    if base.startswith("enum:"):
        return value in base[5:].split("|")
    return False


def schema_validate_output(task: Dict[str, Any], draft: Dict[str, Any], project_schema: Dict[str, Any]) -> List[str]:
    errs: List[str] = []
    if draft.get("status") == "BLOCKED":
        if any(draft.get(Path(k).stem) for k in kind_to_schema_keys(task["kind"])):
            errs.append("BLOCKED output must not contain rows")
        return errs
    if draft.get("status") != "GENERATED":
        errs.append("status must be GENERATED or BLOCKED")
        return errs
    prefix = id_prefix(task)
    for key in kind_to_schema_keys(task["kind"]):
        bucket = Path(key).stem
        rows = draft.get(bucket)
        if not isinstance(rows, list) or not rows:
            errs.append(f"{bucket}: expected at least one row")
            continue
        spec = project_schema["files"][key]
        idfield = spec["id_field"]
        seen = set()
        for row in rows:
            if not isinstance(row, dict):
                errs.append(f"{bucket}: row is not an object")
                continue
            rid = row.get(idfield)
            if not isinstance(rid, str) or not rid.startswith(prefix):
                errs.append(f"{bucket}: {idfield} must start with '{prefix}' (got {rid!r})")
            if rid in seen:
                errs.append(f"{bucket}: duplicate row id {rid}")
            seen.add(rid)
            if set(row) != set(spec["fields"]):
                missing = set(spec["fields"]) - set(row)
                extra = set(row) - set(spec["fields"])
                if missing:
                    errs.append(f"{rid}: missing fields {sorted(missing)}")
                if extra:
                    errs.append(f"{rid}: extra fields {sorted(extra)}")
            for fname, ftype in spec["fields"].items():
                if fname in row and not type_ok(row[fname], ftype, project_schema):
                    errs.append(f"{rid}: {fname}={row[fname]!r} is not {ftype}")
    # Cross-link check for letter_contract.
    if task["kind"] == "letter_contract" and draft.get("status") == "GENERATED":
        letters = draft.get("letters", [])
        contracts = draft.get("contracts", [])
        letter_ids = {r.get("letter_id") for r in letters}
        for c in contracts:
            if c.get("type") != "Letter":
                errs.append(f"{c.get('contract_id')}: letter_contract must use type Letter")
            if c.get("letter_id") not in letter_ids:
                errs.append(f"{c.get('contract_id')}: contract letter_id does not link to generated letter")
            if task.get("from_hub") and c.get("from_hub") != task["from_hub"]:
                errs.append(f"{c.get('contract_id')}: wrong from_hub")
            if task.get("to_hub") and c.get("to_hub") != task["to_hub"]:
                errs.append(f"{c.get('contract_id')}: wrong to_hub")
        for l in letters:
            if task.get("from_hub") and l.get("from_hub") != task["from_hub"]:
                errs.append(f"{l.get('letter_id')}: wrong from_hub")
            if task.get("to_hub") and l.get("to_hub") != task["to_hub"]:
                errs.append(f"{l.get('letter_id')}: wrong to_hub")
    return errs


def load_existing_rows(project_schema: Dict[str, Any]) -> Dict[str, List[Dict[str, Any]]]:
    root = project_root() / "Docs" / "Content"
    out: Dict[str, List[Dict[str, Any]]] = {Path(k).stem: [] for k in project_schema["files"]}
    for f in sorted(root.glob("*.json")):
        try:
            data = json.loads(f.read_text(encoding="utf-8"))
        except Exception:
            continue
        stem = f.stem
        for key, spec in project_schema["files"].items():
            kstem = Path(key).stem
            if stem == kstem or stem.startswith(kstem + "_"):
                rows = data.get(spec["array_key"], [])
                if isinstance(rows, list):
                    out[kstem].extend(r for r in rows if isinstance(r, dict))
    return out


def task_exists(task: Dict[str, Any], rows: Dict[str, List[Dict[str, Any]]]) -> bool:
    kind = task["kind"]
    if kind == "dialogue":
        beats = {task.get("beat")} | set(task.get("beat_aliases", []))
        return any(r.get("npc_id") == task.get("npc_id") and r.get("beat") in beats for r in rows.get("dialogue", []))
    if kind == "letter_contract":
        # Generated task ids are deterministic prefixes; also use route/giver as a weak match only when the beat-like suffix is in ids.
        pref = id_prefix(task)
        return any(str(r.get("contract_id", "")).startswith(pref) for r in rows.get("contracts", []))
    if kind == "letter":
        pref = id_prefix(task)
        return any(str(r.get("letter_id", "")).startswith(pref) for r in rows.get("letters", []))
    if kind == "contract":
        pref = id_prefix(task)
        return any(str(r.get("contract_id", "")).startswith(pref) for r in rows.get("contracts", []))
    return False


def milestone_allowed(task: Dict[str, Any], ignore: bool = False) -> bool:
    if ignore:
        return True
    now = MILESTONE_ORDER.get(current_milestone(), 1)
    need = MILESTONE_ORDER.get(str(task.get("min_milestone", "M1")).upper(), 1)
    return now >= need


def scan_data() -> Dict[str, Any]:
    packs = load_packs()["packs"]
    schema = load_project_schema()
    existing = load_existing_rows(schema)
    report = {"milestone": current_milestone(), "packs": {}, "summary": {"existing": 0, "missing": 0, "blocked": 0, "future": 0}}
    for pname, pack in packs.items():
        items = []
        for t in pack["tasks"]:
            if t.get("blocked"):
                state, reason = "BLOCKED", t["blocked"]
            elif not milestone_allowed(t):
                state, reason = "FUTURE", f"Requires {t.get('min_milestone', 'M1')}; crew config is {current_milestone()}"
            elif task_exists(t, existing):
                state, reason = "EXISTS", "Matching content already present"
            else:
                state, reason = "MISSING", "Ready to generate"
            summary_key = {"EXISTS":"existing", "MISSING":"missing", "BLOCKED":"blocked", "FUTURE":"future"}[state]
            report["summary"][summary_key] += 1
            items.append({"task_id": t["id"], "state": state, "reason": reason, "description": t["description"]})
        report["packs"][pname] = {"description": pack["description"], "items": items}
    return report


def scan_command(args: argparse.Namespace) -> int:
    report = scan_data()
    save_json(HERE / "latest_gap_report.json", report)
    md = [f"# Kith & Collateral content gap report\n\nCurrent milestone: **{report['milestone']}**\n"]
    for pname, p in report["packs"].items():
        md.append(f"\n## {pname}\n{p['description']}\n")
        for item in p["items"]:
            md.append(f"- **{item['state']}** `{item['task_id']}` — {item['description']} — {item['reason']}")
    s = report["summary"]
    md.append(f"\n## Summary\nExisting: {s['existing']} · Missing: {s['missing']} · Blocked: {s['blocked']} · Future milestone: {s['future']}\n")
    (HERE / "latest_gap_report.md").write_text("\n".join(md) + "\n", encoding="utf-8")
    print(f"Content Scan · milestone={report['milestone']}")
    print(f"  Existing: {s['existing']}  Missing: {s['missing']}  Blocked: {s['blocked']}  Future: {s['future']}")
    print(f"  Report: {relative(HERE / 'latest_gap_report.md')}")
    for pname, p in report["packs"].items():
        missing = sum(1 for x in p["items"] if x["state"] == "MISSING")
        blocked = sum(1 for x in p["items"] if x["state"] == "BLOCKED")
        future = sum(1 for x in p["items"] if x["state"] == "FUTURE")
        print(f"  {pname:10s} missing={missing:2d} blocked={blocked:2d} future={future:2d}")
    return 0


def doctor_command(args: argparse.Namespace) -> int:
    cfg = load_config()
    checks: List[Tuple[bool, str]] = []
    checks.append((CONFIG_PATH.exists(), f"pipeline config: {CONFIG_PATH.name}"))
    checks.append((PACKS_PATH.exists(), f"packs: {PACKS_PATH.name}"))
    checks.append((SCHEMA_PATH.exists(), f"schema: {relative(SCHEMA_PATH)}"))
    for p in cfg.get("knowledge_sources", []):
        checks.append(((CREW / p).exists(), f"knowledge source: {p}"))
    pr = project_root()
    checks.append((pr.exists(), f"project root: {relative(pr)}"))
    checks.append(((pr / "Docs" / "Content").exists(), f"content dir: {relative(pr / 'Docs' / 'Content')}"))
    cli = resolve_claude_exe()
    checks.append((cli is not None, f"Claude Code CLI: {cli or cfg.get('claude_command', 'claude')}"))
    checks.append(((CREW / "tools" / "safepoint.py").exists(), "rollback tool: tools/safepoint.py"))
    checks.append(((CREW / "tools" / "validate.py").exists(), "validator: tools/validate.py"))
    print("Kith & Collateral Content Pipeline doctor")
    for ok, name in checks:
        print(f"  [{'PASS' if ok else 'FAIL'}] {name}")
    if cli:
        try:
            v = subprocess.run([cli, "--version"], capture_output=True, text=True, timeout=20)
            print(f"  Claude version: {(v.stdout or v.stderr).strip()}")
        except Exception:
            pass
        mode = "bare (ANTHROPIC_API_KEY)" if bare_mode_on() else "normal login (Pro/Max or API key)"
        print(f"  Auth mode: {mode} · writer model {model_for('writer')} · critic model {model_for('critic')}")
        if getattr(args, "offline", False):
            print("  [SKIP] login check (--offline): generation is NOT proven to work")
        else:
            # A real one-word call: the only way to prove generation will work.
            try:
                out = call_claude("Reply with ok=true.", {"type": "object", "properties": {"ok": {"type": "boolean"}},
                                                         "required": ["ok"], "additionalProperties": False}, "doctor")
                ok = out.get("ok") is True
            except PipelineError as e:
                ok = False
                print(f"    {str(e)[:400]}")
            checks.append((ok, "login check: one real Claude call"))
            print(f"  [{'PASS' if ok else 'FAIL'}] login check: one real Claude call")
    fails = sum(1 for ok, _ in checks if not ok)
    print(f"SUMMARY: {len(checks)-fails} passed, {fails} failed")
    return 1 if fails else 0


def selected_tasks(pack_name: str, force: bool, ignore_milestone: bool, limit: Optional[int]) -> List[Dict[str, Any]]:
    packs = load_packs().get("packs", {})
    if pack_name not in packs:
        raise PipelineError(f"Unknown content pack '{pack_name}'. Choices: {', '.join(sorted(packs))}")
    schema = load_project_schema()
    existing = load_existing_rows(schema)
    out = []
    for t in packs[pack_name]["tasks"]:
        if t.get("blocked"):
            continue
        if not milestone_allowed(t, ignore_milestone):
            continue
        if not force and task_exists(t, existing):
            continue
        out.append(t)
        if limit and len(out) >= limit:
            break
    return out


def write_task_evidence(task_dir: Path, request: Dict[str, Any], retrieval: List[Dict[str, Any]], first: Dict[str, Any], critic1: Dict[str, Any], revision: Optional[Dict[str, Any]], critic2: Optional[Dict[str, Any]], final: Dict[str, Any], schema_errors: List[str]) -> None:
    save_json(task_dir / "request.json", request)
    save_json(task_dir / "retrieval.json", {"query": request["query"], "chunks": retrieval})
    save_json(task_dir / "first_draft.json", first)
    save_json(task_dir / "critic.json", critic1)
    if revision is not None:
        save_json(task_dir / "revision.json", revision)
    if critic2 is not None:
        save_json(task_dir / "critic_after_revision.json", critic2)
    save_json(task_dir / "final.json", final)
    save_json(task_dir / "schema_check.json", {"pass": not schema_errors, "errors": schema_errors})


def task_final_status(final: Dict[str, Any], final_critic: Dict[str, Any], schema_errors: List[str]) -> str:
    if final.get("status") == "BLOCKED":
        return "BLOCKED"
    if schema_errors:
        return "FAIL"
    return "PASS" if final_critic.get("verdict") == "PASS" else "FAIL"


def run_one_task(task: Dict[str, Any], chunks: List[Dict[str, Any]], project_schema: Dict[str, Any], task_dir: Path) -> Dict[str, Any]:
    cfg = load_config()
    found = retrieve(task["query"] + " " + task["description"], chunks, int(cfg.get("top_k", 6)))
    if not found:
        final = {"status": "BLOCKED", "block_reason": "Retriever found no relevant source context.", "notes": "", **{Path(k).stem: [] for k in kind_to_schema_keys(task["kind"])}}
        critic = {"verdict": "FAIL", "issues": [{"category": "retrieval", "row_id": "", "message": "No relevant source context found.", "supporting_rule": "Pipeline requires grounded retrieval before generation."}]}
        write_task_evidence(task_dir, task, found, final, critic, None, None, final, [])
        return {"task_id": task["id"], "status": "BLOCKED", "final": final, "critic": critic}

    pinned = pinned_chunks(task, chunks)
    retrieved = merge_context(pinned, found)          # writer: pinned core + its own retrieval
    existing = load_existing_rows(project_schema)
    needs = open_needs()
    task_needs = needs_for_task(task, needs)

    def checks(draft: Dict[str, Any]) -> List[str]:
        return schema_validate_output(task, draft, project_schema) + content_rule_errors(task, draft, project_schema, existing, needs)

    def critique(draft: Dict[str, Any], errors: List[str], role: str) -> Dict[str, Any]:
        prompt = build_critic_prompt(task, critic_context(task, draft, chunks, pinned), draft, task_needs)
        if errors:
            prompt += "\n\nDETERMINISTIC CHECK ERRORS (these always fail)\n" + "\n".join(f"- {x}" for x in errors)
        return call_claude(prompt, critic_output_schema(), role)

    out_schema = generation_output_schema(task["kind"], project_schema, int(cfg.get("max_rows_per_task", 4)))
    first = call_claude(build_generation_prompt(task, retrieved, project_schema, needs=task_needs), out_schema, "writer")
    first_schema_errors = checks(first)
    critic1 = critique(first, first_schema_errors, "critic")

    revision = None
    critic2 = None
    final = first
    final_critic = critic1
    schema_errors = first_schema_errors

    need_revision = first.get("status") == "GENERATED" and (critic1.get("verdict") == "FAIL" or bool(first_schema_errors))
    if need_revision and int(cfg.get("max_revision_passes", 1)) > 0:
        synthetic_issues = list(critic1.get("issues", []))
        for e in first_schema_errors:
            synthetic_issues.append({"category": "schema", "row_id": "", "message": e, "supporting_rule": "contracts/content.schema.json + pipeline drift checks"})
        revision = call_claude(
            build_generation_prompt(task, retrieved, project_schema, revision=first, issues=synthetic_issues, needs=task_needs),
            out_schema,
            "revision",
        )
        schema_errors = checks(revision)
        critic2 = critique(revision, schema_errors, "critic-after-revision")
        final, final_critic = revision, critic2

    status = task_final_status(final, final_critic, schema_errors)
    write_task_evidence(task_dir, task, retrieved, first, critic1, revision, critic2, final, schema_errors)
    save_json(task_dir / "pending_needs.json", task_needs)
    return {"task_id": task["id"], "status": status, "final": final, "critic": final_critic,
            "schema_errors": schema_errors, "pending_needs": [n["id"] for n in task_needs]}


def aggregate_final(results: List[Dict[str, Any]], project_schema: Dict[str, Any]) -> Dict[str, Any]:
    grouped: Dict[str, List[Dict[str, Any]]] = {Path(k).stem: [] for k in project_schema["files"]}
    task_status = []
    for r in results:
        task_status.append({"task_id": r["task_id"], "status": r["status"], "pending_needs": r.get("pending_needs", [])})
        if r["status"] != "PASS":
            continue
        final = r["final"]
        for bucket in grouped:
            if isinstance(final.get(bucket), list):
                grouped[bucket].extend(final[bucket])
    return {"schema_version": project_schema["schema_version"], "tasks": task_status, "content": grouped}


def make_report(run_path: Path, pack_name: str, results: List[Dict[str, Any]], aggregate: Dict[str, Any]) -> None:
    lines = [
        f"# Kith & Collateral content run — {pack_name}",
        "",
        f"Run id: `{run_path.name}`",
        f"Milestone at run time: `{current_milestone()}`",
        "",
        "## Pipeline",
        "RAG retrieval → first draft → critic → one revision if needed → critic again → deterministic schema check → staging.",
        "Nothing in this run is game content until Isaac approves the run.",
        "",
        "## Results",
    ]
    for r in results:
        task_dir = run_path / "tasks" / re.sub(r"[^a-zA-Z0-9_.-]+", "_", r["task_id"])
        lines.append(f"\n### {r['task_id']} — {r['status']}")
        if r.get("error"):
            # The task threw before writing its evidence files: report the error only.
            lines.append(f"**Error:** {r['error']}")
            continue
        retrieval = load_json(task_dir / "retrieval.json")
        chunks = retrieval.get("chunks", [])
        if chunks:
            c = chunks[0]
            excerpt = re.sub(r"\s+", " ", c["text"]).strip()[:500]
            lines.append(f"**Query:** {retrieval['query']}")
            lines.append(f"**Top retrieved chunk:** `{c['source']}` lines {c['start_line']}-{c['end_line']} — {c['heading']}")
            lines.append(f"> {excerpt}")
        critic = load_json(task_dir / "critic.json")
        issues = critic.get("issues", [])
        lines.append(f"**First critic verdict:** {critic.get('verdict')}")
        if issues:
            for issue in issues[:4]:
                lines.append(f"- {issue.get('category')}: {issue.get('message')} — rule: {issue.get('supporting_rule')}")
        if (task_dir / "revision.json").exists():
            lines.append("**Correction:** A revision was generated and re-checked. See `revision.json` and `critic_after_revision.json`.")
        final = load_json(task_dir / "final.json")
        lines.append("**Final output:**")
        lines.append("```json")
        lines.append(json.dumps(final, indent=2, ensure_ascii=False)[:5000])
        lines.append("```")
    passed = sum(1 for r in results if r["status"] == "PASS")
    failed = sum(1 for r in results if r["status"] == "FAIL")
    blocked = sum(1 for r in results if r["status"] == "BLOCKED")
    lines += ["", "## Summary", f"PASS: {passed} · FAIL: {failed} · BLOCKED: {blocked}", "", "Review `final.json` and this report before promotion."]
    (run_path / "report.md").write_text("\n".join(lines) + "\n", encoding="utf-8")


def run_command(args: argparse.Namespace) -> int:
    tasks = selected_tasks(args.pack, args.force, args.ignore_milestone, args.limit)
    packs = load_packs()["packs"]
    all_pack_tasks = packs[args.pack]["tasks"]
    blocked = [t for t in all_pack_tasks if t.get("blocked")]
    if not tasks:
        print(f"No generatable tasks selected for pack '{args.pack}'.")
        if blocked:
            print(f"  {len(blocked)} task(s) are intentionally blocked by current GDD/schema.")
        print("Use `scan` to see why, or add --force / --ignore-milestone when appropriate.")
        return 0

    schema = load_project_schema()
    chunks = knowledge_chunks()
    rid = args.run_id or now_run_id(args.pack)
    rdir = run_dir(rid)
    if rdir.exists():
        raise PipelineError(f"Run already exists: {rid}")
    (rdir / "tasks").mkdir(parents=True)
    save_json(rdir / "run_manifest.json", {
        "run_id": rid,
        "pack": args.pack,
        "created_at": dt.datetime.now().isoformat(timespec="seconds"),
        "milestone": current_milestone(),
        "forced": bool(args.force),
        "ignore_milestone": bool(args.ignore_milestone),
        "task_ids": [t["id"] for t in tasks],
        "blocked_pack_tasks": [{"id": t["id"], "reason": t["blocked"]} for t in blocked],
        "approved": False,
    })
    print(f"Content Run: {args.pack} · {len(tasks)} task(s) · run={rid}")
    results = []
    for i, task in enumerate(tasks, start=1):
        print(f"  [{i}/{len(tasks)}] {task['id']} ...", flush=True)
        tdir = rdir / "tasks" / re.sub(r"[^a-zA-Z0-9_.-]+", "_", task["id"])
        tdir.mkdir(parents=True)
        try:
            result = run_one_task(task, chunks, schema, tdir)
        except Exception as e:
            result = {"task_id": task["id"], "status": "FAIL", "error": str(e), "final": {}}
            save_json(tdir / "error.json", {"error": str(e)})
        results.append(result)
        print(f"      {result['status']}")
    aggregate = aggregate_final(results, schema)
    save_json(rdir / "final.json", aggregate)
    make_report(rdir, args.pack, results, aggregate)
    passed = sum(1 for x in results if x["status"] == "PASS")
    failed = sum(1 for x in results if x["status"] == "FAIL")
    blocked_count = sum(1 for x in results if x["status"] == "BLOCKED")
    print(f"SUMMARY: {passed} PASS, {failed} FAIL, {blocked_count} BLOCKED")
    print(f"Review: {relative(rdir / 'report.md')}")
    print(f"Final staged content: {relative(rdir / 'final.json')}")
    if passed:
        print(f"Approve later with: python content_pipeline/run.py approve {rid}")
    return 1 if failed else 0


def collect_existing_ids(project_schema: Dict[str, Any]) -> Dict[str, set[str]]:
    rows = load_existing_rows(project_schema)
    ids: Dict[str, set[str]] = {}
    for key, spec in project_schema["files"].items():
        bucket = Path(key).stem
        ids[bucket] = {str(r.get(spec["id_field"])) for r in rows.get(bucket, []) if r.get(spec["id_field"])}
    return ids


LEDGER_PATH = HERE / "APPROVED.md"
LEDGER_HEADER = (
    "# Approved pipeline content (ledger)\n"
    "Written by `run.py approve` / `unapprove` only. The **Producer reads this at every Plan**: each row with\n"
    "re-import `PENDING` needs an Integrator ticket to rebuild the DataTables, and each row with open Needs\n"
    "stays provisional until Isaac closes them. Agents never edit `*_generated_*` content files.\n\n"
    "| Date | Run | Files | Rows | Open Needs | Re-import | Status |\n"
    "|---|---|---|---|---|---|---|\n"
)


def ledger_append(row: str) -> None:
    if not LEDGER_PATH.exists():
        LEDGER_PATH.write_text(LEDGER_HEADER, encoding="utf-8")
    with LEDGER_PATH.open("a", encoding="utf-8") as fh:
        fh.write(row + "\n")


def ledger_mark_withdrawn(run_id: str) -> None:
    if not LEDGER_PATH.exists():
        return
    lines = LEDGER_PATH.read_text(encoding="utf-8").splitlines()
    out = []
    for line in lines:
        if f"`{run_id}`" in line and line.rstrip().endswith("| approved |"):
            line = line.rstrip()[: -len("| approved |")] + f"| WITHDRAWN {dt.date.today().isoformat()} |"
        out.append(line)
    LEDGER_PATH.write_text("\n".join(out) + "\n", encoding="utf-8")


def take_safepoint(label: str) -> Optional[str]:
    """Snapshot via tools/safepoint.py so any approval can be rolled back."""
    sp_path = CREW / "tools" / "safepoint.py"
    if not sp_path.exists():
        print("  warning: tools/safepoint.py missing, no safepoint taken")
        return None
    proc = subprocess.run([sys.executable, str(sp_path), "save", label], capture_output=True, text=True, cwd=str(CREW))
    line = (proc.stdout or proc.stderr).strip().splitlines()
    if proc.returncode != 0:
        raise PipelineError(f"Could not take a safepoint before writing: {' '.join(line)[:400]}")
    print(f"  {line[0] if line else 'safepoint taken'}")
    return line[0].split()[1] if line and line[0].startswith("SAFEPOINT") else None


def validator_content_failures() -> List[str]:
    """Run tools/validate.py and return only content/* and schema FAIL lines (DataTables are expected
    to be stale until the Integrator re-imports)."""
    v = CREW / "tools" / "validate.py"
    if not v.exists():
        return []
    proc = subprocess.run([sys.executable, str(v)], capture_output=True, text=True, cwd=str(CREW))
    return [l.strip() for l in proc.stdout.splitlines()
            if "[FAIL]" in l and ("content/" in l or " schema " in l or "refs" in l)]


def task_min_milestones(task_ids: List[str]) -> Dict[str, str]:
    out = {}
    for pack in load_packs().get("packs", {}).values():
        for t in pack.get("tasks", []):
            if t["id"] in task_ids:
                out[t["id"]] = str(t.get("min_milestone", "M1")).upper()
    return out


def approve_command(args: argparse.Namespace) -> int:
    rdir = run_dir(args.run_id)
    if not rdir.exists():
        raise PipelineError(f"Unknown run id: {args.run_id}")
    manifest = load_json(rdir / "run_manifest.json")
    if manifest.get("approved"):
        print(f"Run {args.run_id} is already approved. Use `unapprove {args.run_id}` to withdraw it.")
        return 0
    final = load_json(rdir / "final.json")
    failed = [x for x in final.get("tasks", []) if x.get("status") != "PASS"]
    if failed and not args.allow_partial:
        raise PipelineError(
            "Run contains FAIL/BLOCKED tasks. Use --allow-partial only if you intentionally want to promote the PASS rows."
        )
    content = final.get("content", {})
    if not any(content.get(k) for k in content):
        raise PipelineError("Run has no PASS content to approve")

    schema = load_project_schema()
    # 1. Schema drift: content generated under another schema version is never re-stamped.
    if final.get("schema_version") != schema["schema_version"]:
        raise PipelineError(
            f"Run was generated under schema v{final.get('schema_version')} but the project is now v{schema['schema_version']}. "
            "Re-run the pack; old rows are never re-stamped."
        )
    # 2. Milestone drift: no future-milestone content enters the game early.
    now = MILESTONE_ORDER.get(current_milestone(), 1)
    early = [f"{t} ({m})" for t, m in task_min_milestones(manifest.get("task_ids", [])).items()
             if MILESTONE_ORDER.get(m, 1) > now]
    if early and not args.ignore_milestone:
        raise PipelineError(
            f"Run contains content for a later milestone than {current_milestone()}: {early[:6]}. "
            "Wait for that milestone, or pass --ignore-milestone if Isaac wants it in early."
        )
    # 3. Re-check every row against TODAY's content (things may have changed since the run).
    existing = load_existing_rows(schema)
    existing_ids = collect_existing_ids(schema)
    problems = []
    for key, rows in content.items():
        schema_key = f"{key}.json"
        if schema_key not in schema["files"]:
            continue
        spec = schema["files"][schema_key]
        for row in rows:
            rid = row.get(spec["id_field"])
            if rid in existing_ids.get(key, set()):
                problems.append(f"duplicate existing id {rid}")
            for fname, ftype in spec["fields"].items():
                if fname not in row or not type_ok(row[fname], ftype, schema):
                    problems.append(f"{rid}: field {fname} fails schema")
    pseudo_task = {"kind": "all"}
    draft = {"status": "GENERATED", **content}
    problems += content_rule_errors(pseudo_task, draft, schema, existing, [])
    if problems:
        raise PipelineError("Refusing promotion:\n  - " + "\n  - ".join(problems[:15]))

    pending = sorted({n for t in final.get("tasks", []) if t.get("status") == "PASS" for n in t.get("pending_needs", [])})
    tag = re.sub(r"[^a-zA-Z0-9_-]+", "_", str(manifest.get("pack", "content"))).lower()
    dest_dir = project_root() / "Docs" / "Content"
    plan = []
    for bucket, rows in content.items():
        if not rows or f"{bucket}.json" not in schema["files"]:
            continue
        array_key = schema["files"][f"{bucket}.json"]["array_key"]
        dest = dest_dir / f"{bucket}_{load_config().get('approved_prefix','generated')}_{tag}_{args.run_id.split('_')[0]}.json"
        if dest.exists():
            raise PipelineError(f"Refusing to overwrite existing generated file: {dest}")
        plan.append((dest, {"schema_version": schema["schema_version"], array_key: rows}, len(rows)))

    print(f"About to promote {sum(n for _, _, n in plan)} row(s) from run {args.run_id} into:")
    for dest, _, n in plan:
        print(f"  {relative(dest)}  ({n} row(s))")
    if pending:
        print(f"  NOTE: these rows depend on OPEN decisions {', '.join(pending)} and stay provisional.")
    if not args.yes:
        answer = input("Type APPROVE to continue: ").strip()
        if answer != "APPROVE":
            print("Approval cancelled. No files changed.")
            return 1

    # 4. Safepoint, then all-or-nothing write: temp files first, then rename; undo on any error.
    sp = take_safepoint(f"before-approve-{args.run_id[:40]}")
    dest_dir.mkdir(parents=True, exist_ok=True)
    temps, written = [], []
    try:
        for dest, payload, _ in plan:
            tmp = dest.with_name(dest.name + ".partial")
            save_json(tmp, payload)
            temps.append((tmp, dest))
        for tmp, dest in temps:
            tmp.replace(dest)
            written.append(dest)
        # 5. Post-write validator: content and cross-file checks must still pass.
        fails = validator_content_failures()
        if fails:
            raise PipelineError("validator rejected the promoted content:\n  " + "\n  ".join(fails[:8]))
    except Exception as e:
        for p in written:
            p.unlink(missing_ok=True)
        for tmp, _ in temps:
            tmp.unlink(missing_ok=True)
        raise PipelineError(f"Approval rolled back, nothing kept. Reason: {e}")

    hashes = {relative(p): hashlib.sha256(p.read_bytes()).hexdigest() for p in written}
    manifest["approved"] = True
    manifest["approved_at"] = dt.datetime.now().isoformat(timespec="seconds")
    manifest["promoted_files"] = list(hashes)
    manifest["safepoint_before"] = sp
    manifest["pending_needs"] = pending
    save_json(rdir / "run_manifest.json", manifest)
    save_json(rdir / "promotion_manifest.json", {"files": hashes, "safepoint_before": sp, "pending_needs": pending})
    ledger_append(
        f"| {dt.date.today().isoformat()} | `{args.run_id}` | {', '.join('`'+Path(f).name+'`' for f in hashes)} | "
        f"{sum(n for _, _, n in plan)} | {', '.join(pending) or '—'} | PENDING | approved |"
    )
    print("APPROVED. New content files written:")
    for p in written:
        print(f"  {relative(p)}")
    print(f"Logged in {relative(LEDGER_PATH)} (the Producer will ticket the DataTable re-import).")
    emit_event("CONTENT_APPROVED", {"run": args.run_id, "files": ",".join(Path(f).name for f in hashes)})
    print(f"Undo with: python content_pipeline/run.py unapprove {args.run_id}")
    return 0


def unapprove_command(args: argparse.Namespace) -> int:
    rdir = run_dir(args.run_id)
    if not rdir.exists():
        raise PipelineError(f"Unknown run id: {args.run_id}")
    manifest = load_json(rdir / "run_manifest.json")
    if not manifest.get("approved"):
        print(f"Run {args.run_id} is not approved. Nothing to withdraw.")
        return 0
    promo = load_json(rdir / "promotion_manifest.json")
    files = promo.get("files", {})
    if isinstance(files, list):  # runs approved by the old pipeline
        files = {f: None for f in files}
    edited = []
    for rel, digest in files.items():
        p = CREW / rel
        if p.exists() and digest and hashlib.sha256(p.read_bytes()).hexdigest() != digest:
            edited.append(rel)
    if edited and not args.force:
        raise PipelineError(f"These files were edited after approval: {edited}. Use --force to withdraw anyway.")
    print(f"About to withdraw run {args.run_id}: move {len(files)} file(s) out of Docs/Content into the run folder.")
    if not args.yes and input("Type UNAPPROVE to continue: ").strip() != "UNAPPROVE":
        print("Cancelled. No files changed.")
        return 1
    take_safepoint(f"before-unapprove-{args.run_id[:40]}")
    back = rdir / "withdrawn"
    back.mkdir(exist_ok=True)
    for rel in files:
        p = CREW / rel
        if p.exists():
            shutil.move(str(p), str(back / p.name))
    manifest["approved"] = False
    manifest["withdrawn_at"] = dt.datetime.now().isoformat(timespec="seconds")
    save_json(rdir / "run_manifest.json", manifest)
    ledger_mark_withdrawn(args.run_id)
    print(f"WITHDRAWN. Files kept in {relative(back)}. The Integrator must re-import the DataTables again.")
    return 0


def list_runs_command(args: argparse.Namespace) -> int:
    base = run_dir("_").parent
    if not base.exists():
        print("No runs yet.")
        return 0
    rows = []
    for d in sorted((p for p in base.iterdir() if p.is_dir()), reverse=True):
        mf = d / "run_manifest.json"
        if mf.exists():
            try:
                m = load_json(mf)
                rows.append((d.name, m.get("pack"), m.get("milestone"), m.get("approved", False)))
            except Exception:
                pass
    if not rows:
        print("No runs yet.")
        return 0
    print("Recent content runs:")
    for rid, pack, milestone, approved in rows[:30]:
        print(f"  {rid}  pack={pack} milestone={milestone} approved={'yes' if approved else 'no'}")
    return 0


def art_command(args: argparse.Namespace) -> int:
    packs = load_packs().get("art_packs", {})
    if args.pack not in packs:
        raise PipelineError(f"Unknown art pack '{args.pack}'. Choices: {', '.join(sorted(packs))}")
    chunks = knowledge_chunks()
    cfg = load_config()
    rid = args.run_id or now_run_id("art-" + args.pack)
    rdir = run_dir(rid)
    if rdir.exists():
        raise PipelineError(f"Run already exists: {rid}")
    rdir.mkdir(parents=True)
    save_json(rdir / "run_manifest.json", {
        "run_id": rid, "pack": f"art:{args.pack}", "created_at": dt.datetime.now().isoformat(timespec="seconds"),
        "milestone": current_milestone(), "approved": False, "art_only": True,
    })
    outputs = []
    for task in packs[args.pack]["tasks"]:
        retrieved = retrieve(task["query"] + " " + task["description"], chunks, int(cfg.get("top_k", 6)))
        prompt = f"""You are creating a concept-art production prompt for Kith & Collateral.
Use only the retrieved project material below. Preserve the realistic sci-fi bounty-hunter direction. Clearly separate confirmed project facts from proposed visual details. Do not invent new gameplay or lore. The prompt must be useful for an image-generation/concept-art tool.

TASK
{json.dumps(task, indent=2)}

RETRIEVED CONTEXT
{stage_context(task, retrieved)}
"""
        out = call_claude(prompt, art_output_schema(), "concept-art-prompt")
        outputs.append({"task": task, "retrieval": retrieved, "output": out})
        name = re.sub(r"[^a-zA-Z0-9_-]+", "_", task["id"])
        (rdir / f"{name}.txt").write_text(out["prompt_text"].strip() + "\n", encoding="utf-8")
    save_json(rdir / "art_outputs.json", outputs)
    print(f"Generated {len(outputs)} concept-art prompt(s).")
    print(f"Output: {relative(rdir)}")
    return 0


def menu_command(args: argparse.Namespace) -> int:
    while True:
        print("\nSAND & DELIVER CONTENT PIPELINE")
        print("1  Doctor / connection check")
        print("2  Content Scan")
        print("3  Assignment demo (3 outputs)")
        print("4  Run clerks")
        print("5  Run traders")
        print("6  Run terminus")
        print("7  Run named story content")
        print("8  Run contracts")
        print("9  Concept-art prompts: houses")
        print("10 Concept-art prompts: UI")
        print("11 List runs")
        print("12 Approve a run")
        print("13 Withdraw (unapprove) a run")
        print("14 Rollback: list / restore safepoints")
        print("0  Exit")
        choice = input("\nChoose: ").strip()
        try:
            if choice == "0":
                return 0
            if choice == "1":
                doctor_command(argparse.Namespace(offline=False))
            elif choice == "2":
                scan_command(argparse.Namespace())
            elif choice in {"3", "4", "5", "6", "7", "8"}:
                pack = {"3":"demo", "4":"clerks", "5":"traders", "6":"terminus", "7":"named", "8":"contracts"}[choice]
                ignore = pack in {"demo", "terminus", "named"}
                run_command(argparse.Namespace(pack=pack, force=(pack == "demo"), ignore_milestone=ignore, limit=None, run_id=None))
            elif choice in {"9", "10"}:
                pack = "houses" if choice == "9" else "ui"
                art_command(argparse.Namespace(pack=pack, run_id=None))
            elif choice == "11":
                list_runs_command(argparse.Namespace())
            elif choice == "12":
                list_runs_command(argparse.Namespace())
                rid = input("Run id to approve: ").strip()
                approve_command(argparse.Namespace(run_id=rid, allow_partial=False, yes=False, ignore_milestone=False))
            elif choice == "13":
                list_runs_command(argparse.Namespace())
                rid = input("Run id to withdraw: ").strip()
                unapprove_command(argparse.Namespace(run_id=rid, yes=False, force=False))
            elif choice == "14":
                sp = [sys.executable, str(CREW / "tools" / "safepoint.py")]
                subprocess.run(sp + ["list"], cwd=str(CREW))
                name = input("Safepoint to restore (blank = cancel): ").strip()
                if name:
                    subprocess.run(sp + ["restore", name], cwd=str(CREW))
            else:
                print("Unknown option.")
        except PipelineError as e:
            print(f"ERROR: {e}")


def build_parser() -> argparse.ArgumentParser:
    ap = argparse.ArgumentParser(description="Kith & Collateral production content pipeline")
    sub = ap.add_subparsers(dest="command", required=True)
    dr = sub.add_parser("doctor", help="Check project paths, Claude Code CLI and login (one tiny real call)")
    dr.add_argument("--offline", action="store_true", help="Skip the real login check")
    dr.set_defaults(func=doctor_command)
    sub.add_parser("scan", help="Find missing, blocked and future content").set_defaults(func=scan_command)

    r = sub.add_parser("run", help="Generate a staged content pack")
    r.add_argument("pack", help="demo, clerks, traders, terminus, named, contracts")
    r.add_argument("--force", action="store_true", help="Generate even if matching content already exists")
    r.add_argument("--ignore-milestone", action="store_true", help="Allow future-milestone content (useful for assignment proof)")
    r.add_argument("--limit", type=int, default=None, help="Generate only the first N selected tasks")
    r.add_argument("--run-id", default=None, help="Optional fixed run id")
    r.set_defaults(func=run_command)

    a = sub.add_parser("approve", help="Promote PASS rows from a staged run into new Docs/Content JSON files")
    a.add_argument("run_id")
    a.add_argument("--allow-partial", action="store_true", help="Promote PASS rows even if other tasks failed/blocked")
    a.add_argument("--yes", action="store_true", help="Non-interactive approval; use only after review")
    a.add_argument("--ignore-milestone", action="store_true", help="Allow rows for a later milestone into the game now")
    a.set_defaults(func=approve_command)

    u = sub.add_parser("unapprove", help="Withdraw an approved run: move its files out of Docs/Content")
    u.add_argument("run_id")
    u.add_argument("--yes", action="store_true")
    u.add_argument("--force", action="store_true", help="Withdraw even if the files were edited after approval")
    u.set_defaults(func=unapprove_command)

    ar = sub.add_parser("art", help="Generate grounded concept-art prompt packs")
    ar.add_argument("pack", help="houses or ui")
    ar.add_argument("--run-id", default=None)
    ar.set_defaults(func=art_command)

    sub.add_parser("list", help="List previous staged runs").set_defaults(func=list_runs_command)
    sub.add_parser("menu", help="Interactive menu").set_defaults(func=menu_command)
    return ap


def main() -> int:
    try:
        args = build_parser().parse_args()
        return int(args.func(args) or 0)
    except PipelineError as e:
        print(f"ERROR: {e}", file=sys.stderr)
        return 2
    except KeyboardInterrupt:
        print("\nCancelled.")
        return 130


if __name__ == "__main__":
    raise SystemExit(main())
