#!/usr/bin/env python3
"""Kith & Collateral crew validator.

Checks that the crew's outputs fit together:
  1. contracts/content.schema.json exists and is well formed      (Mechanic)
  2. every Docs/Content/*.json matches that schema                 (Writer)
  3. one Content/Data/DT_<Type>.csv per content type, rows = all ids of that type (Integrator)
  4. every symbol in contracts/API.md is declared in Source/ .h    (Mechanic)
  5. every output path listed in orders/<milestone>.md exists      (all agents)
  6. refs: next_line_id / requires_flag_id / letter_id point at rows or flags that exist (drift guard)
  7. schema lock: a locked content.schema.json may only change with `--lock-schema` (Isaac / schema ticket)
  DataTables are checked cell by cell and column by column against the JSON, not just by row id.
  The first output line prints this validator's own hash, so an edited validator is visible in every gate.

Standard library only. Exit code 0 = all checks pass, 1 = at least one failure.

Usage:
  python tools/validate.py                       # root and milestone read from config.md
  python tools/validate.py --root build --milestone M1
  python tools/validate.py --lock-schema         # record the current schema as the locked one
"""
import hashlib
import argparse
import csv
import json
import re
import sys
from pathlib import Path

CREW = Path(__file__).resolve().parent.parent
results = []  # (status, check, detail)


def record(status, check, detail=""):
    results.append((status, check, detail))


def read_config():
    cfg = {}
    path = CREW / "config.md"
    if path.exists():
        for line in path.read_text(encoding="utf-8").splitlines():
            m = re.match(r"^\s*-?\s*`?(\w+)`?\s*:\s*`?([^`#]+?)`?\s*(#.*)?$", line)
            if m:
                cfg[m.group(1).strip().lower()] = m.group(2).strip()
    return cfg


# ---------- type checking for the content schema ----------
def type_ok(value, spec, schema):
    nullable = spec.endswith("?")
    base = spec[:-1] if nullable else spec
    if value is None:
        return nullable
    if base == "string":
        return isinstance(value, str) and value.strip() != ""
    if base == "text":
        return isinstance(value, str) and value.strip() != ""
    if base == "int":
        return isinstance(value, int) and not isinstance(value, bool)
    if base == "number":
        return isinstance(value, (int, float)) and not isinstance(value, bool)
    if base == "bool":
        return isinstance(value, bool)
    if base == "npc_id":
        return value in schema.get("npc_ids", [])
    if base == "hub_id":
        return value in schema.get("hub_ids", [])
    if base == "flag_id":
        return isinstance(value, str) and re.fullmatch(r"[a-z_]+\.[a-z0-9_]+", value) is not None
    if base.startswith("enum:"):
        return value in base[5:].split("|")
    if base.startswith("array"):
        return isinstance(value, list)
    if base == "object":
        return isinstance(value, dict)
    return False


def load_schema():
    path = CREW / "contracts" / "content.schema.json"
    if not path.exists():
        record("FAIL", "schema", "contracts/content.schema.json missing (Mechanic output)")
        return None
    try:
        schema = json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as e:
        record("FAIL", "schema", f"content.schema.json is not valid JSON: {e}")
        return None
    problems = []
    for key in ("schema_version", "files", "npc_ids", "hub_ids"):
        if key not in schema:
            problems.append(f"missing '{key}'")
    for fname, spec in schema.get("files", {}).items():
        for key in ("array_key", "id_field", "row_struct", "fields"):
            if key not in spec:
                problems.append(f"{fname}: missing '{key}'")
        # DEC-0041: field_rules may only hold pattern / forbid_pattern, each a compilable regex, on a declared field
        for field, rules in spec.get("field_rules", {}).items():
            if field not in spec.get("fields", {}):
                problems.append(f"{fname}: field_rules for unknown field '{field}'")
            for rname, rx in (rules.items() if isinstance(rules, dict) else [("?", None)]):
                try:
                    if rname not in ("pattern", "forbid_pattern") or not isinstance(rx, str):
                        raise ValueError
                    re.compile(rx)
                except (ValueError, re.error):
                    problems.append(f"{fname}: field_rules.{field}.{rname} is not a known rule with a valid regex")
    if problems:
        record("FAIL", "schema", "; ".join(problems))
        return None
    record("PASS", "schema", f"v{schema['schema_version']}, {len(schema['files'])} content file type(s)")
    return schema


def resolve_spec(schema, fname):
    """Exact key first; else the schema key whose stem the file name starts with
    (letters_act1.json -> letters.json), as documented in contracts/SCHEMA.md."""
    if fname in schema["files"]:
        return fname
    stem = Path(fname).stem
    for key in sorted(schema["files"], key=len, reverse=True):
        kstem = Path(key).stem
        if stem == kstem or stem.startswith(kstem + "_"):
            return key
    return None


ROWS_BY_TYPE = {}  # schema key -> list of rows (for refs and DataTable cell checks)


def check_content(root, schema):
    content_dir = root / "Docs" / "Content"
    ids_by_file = {}
    if not content_dir.exists():
        record("FAIL", "content", f"{content_dir} missing (Writer output)")
        return ids_by_file
    # Hand-written files first, pipeline (*_generated_*) files last: a clash is blamed on the newer file.
    files = sorted(content_dir.glob("*.json"), key=lambda f: ("_generated_" in f.name, f.name))
    if not files:
        record("FAIL", "content", "no content JSON files found")
    all_flags = {}
    for f in files:
        key = resolve_spec(schema, f.name)
        spec = schema["files"].get(key) if key else None
        if spec is None:
            record("FAIL", f"content/{f.name}", "file type not defined in content.schema.json")
            continue
        try:
            data = json.loads(f.read_text(encoding="utf-8"))
        except json.JSONDecodeError as e:
            record("FAIL", f"content/{f.name}", f"invalid JSON: {e}")
            continue
        errs = []
        if data.get("schema_version") != schema["schema_version"]:
            errs.append(f"schema_version {data.get('schema_version')} != {schema['schema_version']}")
        rows = data.get(spec["array_key"])
        if not isinstance(rows, list) or not rows:
            errs.append(f"'{spec['array_key']}' missing or empty")
            rows = []
        seen = set()
        for i, row in enumerate(rows):
            rid = row.get(spec["id_field"], f"#{i}")
            for field, ftype in spec["fields"].items():
                if field not in row:
                    errs.append(f"{rid}: missing field '{field}'")
                elif not type_ok(row[field], ftype, schema):
                    errs.append(f"{rid}: field '{field}'={row[field]!r} is not {ftype}")
            for field, rules in spec.get("field_rules", {}).items():
                if isinstance(row.get(field), str):  # DEC-0041: L0 no-numbers rule and key shape
                    if "pattern" in rules and not re.search(rules["pattern"], row[field]):
                        errs.append(f"{rid}: field {field} does not match {rules['pattern']}")
                    if "forbid_pattern" in rules and re.search(rules["forbid_pattern"], row[field]):
                        errs.append(f"{rid}: field {field} matches forbidden {rules['forbid_pattern']}")
            for field in row:
                if field not in spec["fields"]:
                    errs.append(f"{rid}: unknown field '{field}'")
            if rid in seen:
                errs.append(f"duplicate id {rid}")
            seen.add(rid)
            for field, ftype in spec["fields"].items():
                if ftype.rstrip("?") == "flag_id" and field.endswith("flag_id") and not field.startswith("requires") and row.get(field):
                    flag = row[field]
                    if flag in all_flags and all_flags[flag] != f"{f.name}:{rid}":
                        errs.append(f"{rid}: flag_id {flag} already set by {all_flags[flag]}")
                    all_flags[flag] = f"{f.name}:{rid}"
        ids_by_file.setdefault(key, []).extend(r.get(spec["id_field"]) for r in rows)
        ROWS_BY_TYPE.setdefault(key, []).extend(r for r in rows if isinstance(r, dict))
        if errs:
            record("FAIL", f"content/{f.name}", "; ".join(errs[:8]) + (" ..." if len(errs) > 8 else ""))
        else:
            record("PASS", f"content/{f.name}", f"{len(rows)} row(s)")
    return ids_by_file


def csv_cell(v):
    """How the Integrator writes a JSON value into a DataTable CSV cell."""
    if v is None:
        return ""
    if isinstance(v, bool):
        return "True" if v else "False"
    if isinstance(v, (list, dict)):
        return json.dumps(v, ensure_ascii=False)
    return str(v)


def check_refs(schema):
    """Every link between rows points at something that exists."""
    lines = ROWS_BY_TYPE.get("dialogue.json", [])
    letters = ROWS_BY_TYPE.get("letters.json", [])
    contracts = ROWS_BY_TYPE.get("contracts.json", [])
    line_ids = {r.get("line_id") for r in lines}
    letter_ids = {r.get("letter_id") for r in letters}
    flags = set()
    for rows in ROWS_BY_TYPE.values():
        for r in rows:
            for k, v in r.items():
                if k.endswith("flag_id") and not k.startswith("requires") and v:
                    flags.add(v)
    errs, n = [], 0
    for r in lines:
        if r.get("next_line_id"):
            n += 1
            if r["next_line_id"] not in line_ids:
                errs.append(f"{r.get('line_id')}: next_line_id {r['next_line_id']} doesn't exist")
    for rows in ROWS_BY_TYPE.values():
        for r in rows:
            if r.get("requires_flag_id"):
                n += 1
                if r["requires_flag_id"] not in flags:
                    rid = next((v for k, v in r.items() if k.endswith("_id")), "?")
                    errs.append(f"{rid}: requires_flag_id {r['requires_flag_id']} is never set")
    for r in contracts:
        if r.get("letter_id"):
            n += 1
            if r["letter_id"] not in letter_ids:
                errs.append(f"{r.get('contract_id')}: letter_id {r['letter_id']} doesn't exist")
    if errs:
        record("FAIL", "refs", "; ".join(errs[:6]) + (" ..." if len(errs) > 6 else ""))
    else:
        record("PASS", "refs", f"{n} link(s) between rows all resolve")


LOCK = CREW / "contracts" / "schema.lock"


def schema_hash():
    return hashlib.sha256((CREW / "contracts" / "content.schema.json").read_bytes()).hexdigest()[:16]


def check_schema_lock(schema):
    if not schema.get("locked"):
        record("PASS", "schema-lock", "schema not locked (changes allowed)")
        return
    if not LOCK.exists():
        record("FAIL", "schema-lock", "schema says locked but contracts/schema.lock is missing; run: python tools/validate.py --lock-schema")
        return
    want = LOCK.read_text(encoding="utf-8").split()[0]
    have = schema_hash()
    if have != want:
        record("FAIL", "schema-lock", f"locked schema changed (hash {have} != lock {want}). Needs a schema-change ticket, then --lock-schema")
    else:
        record("PASS", "schema-lock", f"v{schema['schema_version']} matches lock {want}")


def check_datatables(root, schema, ids_by_file):
    data_dir = root / "Content" / "Data"
    for fname, ids in ids_by_file.items():
        stem = Path(fname).stem
        dt_name = "DT_" + "".join(p.capitalize() for p in stem.split("_"))
        csv_path = data_dir / f"{dt_name}.csv"
        uasset = data_dir / f"{dt_name}.uasset"
        if uasset.exists() and not csv_path.exists():
            record("PASS", f"datatable/{dt_name}", "imported .uasset present (live mode)")
            continue
        if not csv_path.exists():
            record("FAIL", f"datatable/{dt_name}", f"{csv_path} missing (Integrator output)")
            continue
        with csv_path.open(encoding="utf-8", newline="") as fh:
            rows = list(csv.reader(fh))
        if not rows:
            record("FAIL", f"datatable/{dt_name}", "empty CSV")
            continue
        header, body = rows[0], rows[1:]
        spec = schema["files"][fname]
        expected_cols = len(spec["fields"])
        errs = []
        if header[0] not in ("---", "Name", "RowName"):
            errs.append(f"first header must be Name/---, got '{header[0]}'")
        want = list(spec["fields"])
        if header[1:] != want:
            errs.append(f"columns {header[1:]} != schema fields {want}")
        csv_ids = [r[0] for r in body if r]
        by_id = {r[0]: r for r in body if r}
        stale = []
        if header[1:] == want:
            for row in ROWS_BY_TYPE.get(fname, []):
                rid = row.get(spec["id_field"])
                cells = by_id.get(rid)
                if cells is None:
                    continue
                for i, field in enumerate(want, start=1):
                    if i >= len(cells) or cells[i] != csv_cell(row.get(field)):
                        stale.append(f"{rid}.{field}")
        if stale:
            errs.append(f"CSV out of date with JSON at {stale[:5]}" + (" ..." if len(stale) > 5 else ""))
        missing = [i for i in ids if i not in csv_ids]
        extra = [i for i in csv_ids if i not in ids]
        if missing:
            errs.append(f"rows missing for {missing[:5]}")
        if extra:
            errs.append(f"rows not in source JSON {extra[:5]}")
        if errs:
            record("FAIL", f"datatable/{dt_name}", "; ".join(errs))
        else:
            record("PASS", f"datatable/{dt_name}", f"{len(csv_ids)} row(s) match all {Path(fname).stem}*.json content")


def check_api(root):
    api = CREW / "contracts" / "API.md"
    if not api.exists():
        record("FAIL", "api", "contracts/API.md missing (Mechanic output)")
        return
    symbols = []
    for line in api.read_text(encoding="utf-8").splitlines():
        m = re.match(r"^\|\s*`([A-Za-z_][A-Za-z0-9_]*)", line)
        if m:
            symbols.append(m.group(1))
    if not symbols:
        record("FAIL", "api", "no symbols listed in API.md tables")
        return
    headers = list((root / "Source").rglob("*.h"))
    text = "\n".join(h.read_text(encoding="utf-8", errors="ignore") for h in headers)
    missing = [s for s in symbols if not re.search(r"\b" + re.escape(s) + r"\b", text)]
    if missing:
        record("FAIL", "api", f"{len(missing)}/{len(symbols)} symbols not declared in Source/*.h: {missing[:8]}")
    else:
        record("PASS", "api", f"{len(symbols)} symbols declared across {len(headers)} header(s)")


def check_orders(root, milestone):
    order = CREW / "orders" / f"{milestone}.md"
    if not order.exists():
        record("FAIL", "order", f"orders/{milestone}.md missing (Producer output)")
        return
    text = order.read_text(encoding="utf-8")
    tickets = re.findall(r"^###\s+(\S+)", text, re.M)
    paths = re.findall(r"^Outputs:\s*(.+)$", text, re.M)
    missing = []
    count = 0
    for line in paths:
        for p in re.findall(r"`([^`]+)`", line):
            if "<" in p or "*" in p or not ("/" in p or re.search(r"\.\w+$", p)):
                continue  # skip placeholders and non-path tokens (e.g. delegate names)
            count += 1
            target = (CREW / p) if p.startswith(("contracts/", "reports/", "orders/", "runs/")) else (root / p)
            if not target.exists():
                missing.append(p)
    if missing:
        record("FAIL", "order", f"{len(missing)}/{count} ticket outputs missing: {missing[:8]}")
    else:
        record("PASS", "order", f"{len(tickets)} ticket(s), all {count} listed outputs exist")


def main():
    cfg = read_config()
    ap = argparse.ArgumentParser(description="Validate Kith & Collateral crew output")
    ap.add_argument("--root", default=cfg.get("project_root", "build"))
    ap.add_argument("--milestone", default=cfg.get("milestone", "M1"))
    ap.add_argument("--lock-schema", action="store_true", help="record the current content.schema.json as locked")
    args = ap.parse_args()
    if args.lock_schema:
        LOCK.write_text(f"{schema_hash()}  content.schema.json  locked by --lock-schema\n", encoding="utf-8")
        print(f"Schema locked at {schema_hash()} -> {LOCK.relative_to(CREW)}")
        sys.exit(0)
    root = Path(args.root)
    if not root.is_absolute():
        root = (CREW / root).resolve()

    schema = load_schema()
    ids = check_content(root, schema) if schema else {}
    if schema:
        check_schema_lock(schema)
        check_refs(schema)
        check_datatables(root, schema, ids)
    check_api(root)
    check_orders(root, args.milestone)

    width = max(len(c) for _, c, _ in results) if results else 10
    me = hashlib.sha256(Path(__file__).read_bytes()).hexdigest()[:12]
    print(f"Kith & Collateral crew validator · root={root} · milestone={args.milestone} · validator {me}")
    for status, check, detail in results:
        print(f"  [{status}] {check.ljust(width)}  {detail}")
    fails = sum(1 for s, _, _ in results if s == "FAIL")
    print(f"SUMMARY: {len(results) - fails} passed, {fails} failed")
    sys.exit(1 if fails else 0)


if __name__ == "__main__":
    main()
