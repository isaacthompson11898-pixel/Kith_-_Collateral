"""Install missing Codex roles beside this script; never replace existing roles.

Python 3.11+ only, with no third-party dependencies. Source headers use the
repository's flat `key: literal value` format (not general YAML).
"""

import json
from pathlib import Path
import re
import sys

try:
    import tomllib
except ImportError:
    sys.exit("Install FAILED: Python 3.11 or newer is required for TOML validation.")


REQUIRED = (
    "kc-lead-tech", "kc-lead-design", "kc-lead-art", "kc-cpp-engineer",
    "kc-unreal-operator", "kc-debug", "kc-quest-designer", "kc-dialogue-writer",
    "kc-balance-analyst", "kc-level-builder", "kc-design-reviewer",
    "kc-blender-prep", "kc-procedural-builder", "kc-lookdev", "kc-qa-reviewer",
    "kc-planner",
)
FIELDS = ("name", "description", "developer_instructions")


def validate_definition(data, path):
    for field in FIELDS:
        if not isinstance(data.get(field), str) or not data[field].strip():
            raise ValueError(f"{path}: missing or empty string field {field}")
    if data["name"] != path.stem:
        raise ValueError(f"{path}: identity conflicts with filename: {data['name']}")
    return data["name"]


def convert_source(path):
    text = path.read_text(encoding="utf-8-sig")
    match = re.fullmatch(r"---\n(.*?)\n---\n(.*)", text, re.DOTALL)
    if not match:
        raise ValueError(f"{path}: expected delimited flat source header")
    header = {}
    for line in match[1].splitlines():
        key, separator, value = line.partition(": ")
        if not separator or key not in {"name", "description", "model", "tools"}:
            raise ValueError(f"{path}: unsupported source header line {line!r}")
        if key in header or not value.strip():
            raise ValueError(f"{path}: duplicate or empty header field {key}")
        header[key] = value
    if set(header) != {"name", "description", "model", "tools"}:
        raise ValueError(f"{path}: incomplete source header")
    data = {"name": header["name"], "description": header["description"],
            "developer_instructions": match[2]}
    validate_definition(data, path)
    # JSON basic strings are valid TOML strings. Round-trip validation catches
    # unsupported escapes, while preserving all instruction text verbatim.
    serialized = "".join(f"{key} = {json.dumps(value, ensure_ascii=False)}\n"
                         for key, value in data.items())
    if tomllib.loads(serialized) != data:
        raise ValueError(f"{path}: TOML serialization did not round-trip")
    return serialized.encode("utf-8")


def inventory(target):
    identities = {}
    for path in sorted(target.glob("*.toml")):
        if path.is_symlink():
            raise ValueError(f"{path}: linked agent definitions are unsupported")
        data = tomllib.loads(path.read_text(encoding="utf-8"))
        identity = validate_definition(data, path)
        if identity.casefold() in identities:
            raise ValueError(f"{path}: duplicate identity {identity}")
        identities[identity.casefold()] = path
    return identities


def install(root):
    target = root / ".Codex" / "agents"
    for directory in (target.parent, target):
        # is_junction was added in 3.12; realpath comparison also works on 3.11.
        if directory.is_symlink() or directory.resolve() != directory.absolute():
            raise ValueError(f"{directory}: linked target directories are unsupported")
        if directory.exists() and not directory.is_dir():
            raise ValueError(f"{directory}: expected a directory")
    # Validate ALL sources and existing definitions before creating directories
    # or files, even if no agents need to be added on this run.
    generated = {name: convert_source(root / "install-agents" / f"{name}.md")
                 for name in REQUIRED}
    existing = inventory(target)
    missing = [name for name in REQUIRED if name not in existing]
    for name in missing:
        if (target / f"{name}.toml").exists():
            raise ValueError(f"{name}: target filename conflicts with existing identity")
    created = []
    try:
        if missing:
            target.mkdir(parents=True, exist_ok=True)
        for name in missing:
            path = target / f"{name}.toml"
            # Exclusive creation guards against another process changing the
            # directory after preflight. Only this run's new files are rolled back.
            with path.open("xb") as stream:
                created.append(path)
                stream.write(generated[name])
        final = inventory(target)
        if not set(REQUIRED).issubset(final):
            raise ValueError("final inventory is missing required identities")
    except Exception:
        for path in reversed(created):
            path.unlink()
        raise
    for name in REQUIRED:
        print(f"{'ADDED' if name in missing else 'PRESERVED'}: {name}")
    print(f"Installed: {len(missing)} added, {len(REQUIRED) - len(missing)} preserved; "
          f"all {len(REQUIRED)} required Codex agents validated.")
    print("Restart Codex in this workspace to load the installed agents.")


def main():
    try:
        install(Path(__file__).resolve().parent)
    except (OSError, ValueError) as error:
        print(f"Install FAILED: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
