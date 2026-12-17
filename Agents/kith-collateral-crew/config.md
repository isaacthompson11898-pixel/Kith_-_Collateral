# Crew config
Read by every agent and by `tools/validate.py`. Isaac edits this file. Agents never change it.

- mode: live            # paper = write game files only, no Unreal needed · live = compile with UBT + edit through Unreal MCP
- project_root: G:\.GAME_DEV_\Unreal Projects\Kith_&_Collateral    # the folder holding KithCollateral.uproject
- module: KithCollateral # UE game module: C++ goes in <project_root>/Source/<module>/, API macro KITHCOLLATERAL_API
- milestone: M0          # the milestone the next "Run" works on
- ue_root:G:\Epic Games\UE_5.8             # live mode: your engine folder (used by tools/ue.py)
