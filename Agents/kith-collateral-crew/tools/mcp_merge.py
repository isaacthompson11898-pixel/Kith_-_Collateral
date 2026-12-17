#!/usr/bin/env python3
"""Add the studio's MCP servers to .mcp.json without touching servers Isaac already has.

  python tools/mcp_merge.py            # merge install-agents/mcp.json into .mcp.json
  python tools/mcp_merge.py --check    # list servers that would be added; change nothing

Existing entries win: a server already in .mcp.json is never overwritten.
"""
from __future__ import annotations

import json
import sys
from pathlib import Path

CREW = Path(__file__).resolve().parent.parent
SRC = CREW / "install-agents" / "mcp.json"
DST = CREW / ".mcp.json"


def merge(src: dict, dst: dict) -> list[str]:
    servers = dst.setdefault("mcpServers", {})
    added = []
    for name, cfg in src.get("mcpServers", {}).items():
        if name not in servers:
            servers[name] = cfg
            added.append(name)
    return added


def main(argv: list[str]) -> int:
    src = json.loads(SRC.read_text(encoding="utf-8"))
    dst = json.loads(DST.read_text(encoding="utf-8")) if DST.exists() else {}
    added = merge(src, dst)
    if "--check" in argv:
        print("would add: " + (", ".join(added) or "nothing"))
        return 0
    if added:
        DST.write_text(json.dumps(dst, indent=2) + "\n", encoding="utf-8")
    print("MCP servers added: " + (", ".join(added) or "none (all present)"))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
