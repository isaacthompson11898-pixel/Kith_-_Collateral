# Install the studio agents
Double-click **`INSTALL_AGENTS.bat`** in the crew folder. It:
1. removes the retired 4-agent crew (`sd-producer`, `sd-mechanic`, `sd-writer`, `sd-integrator`; kept for reference in `_retired/`),
2. copies the 16 studio agents (3 leads, 13 subcontractors) into `.claude/agents/`,
3. copies `settings.json` (deny rules + `unreal-mcp` enabled) to `.claude/settings.json`,
4. installs PyYAML if it's missing and runs `tools/kb.py check`.

These files are the source of truth: change an agent here, then run the installer again.
The Producer stops a run if any agent is missing rather than using a general-purpose agent.

**Blender MCP for Claude Code:** the Blender server currently lives in the Claude desktop app only. Add the same server
to this folder's `.mcp.json` under the name `blender` (copy its command from the desktop app's MCP settings), so the
Blender subcontractors' `mcp__blender` tools exist in Claude Code.
