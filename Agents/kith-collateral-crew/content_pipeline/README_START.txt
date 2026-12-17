SAND & DELIVER CONTENT PIPELINE - START HERE

1. The `content_pipeline` folder lives inside the crew folder
   (sand-deliver-dev-crew, or GAME.DEV/crew in the GitHub copy).

2. Open a terminal in the crew folder.

3. Check everything is connected, including a real one-line login test:
   python content_pipeline/run.py doctor
   (use `doctor --offline` to skip the login test)

   LOGIN: the pipeline uses your normal Claude Code login (Pro/Max). If `claude` isn't signed in,
   run `claude` once and log in. `use_bare_mode` is "auto": it only uses --bare when ANTHROPIC_API_KEY
   is set, because --bare ignores a Pro login.

4. See what content is missing:
   python content_pipeline/run.py scan

5. Generate the 3 assignment test outputs:
   python content_pipeline/run.py run demo --force --ignore-milestone

   Other useful runs:
   python content_pipeline/run.py run clerks
   python content_pipeline/run.py run traders
   python content_pipeline/run.py run terminus --ignore-milestone
   python content_pipeline/run.py run named --ignore-milestone
   python content_pipeline/run.py run contracts

6. The output is saved in:
   GAME.DEV/crew/content_pipeline/runs/<RUN_ID>/

   Each run contains:
   - request.json          = what was asked for
   - retrieval.json        = GDD chunks the AI used (RAG evidence)
   - first_draft.json      = first generated version
   - critic.json           = what the critic found
   - revision.json         = corrected version if needed
   - final.json            = final checked content
   - report.md             = easy-to-read assignment evidence

7. NOTHING enters the game automatically.
   Review final.json and report.md first.

8. When happy with a run, promote it into Docs/Content:
   python content_pipeline/run.py approve <RUN_ID>

   The pipeline asks you to type APPROVE before writing anything. Approval is all-or-nothing:
   - it refuses rows from an older schema version or a later milestone (unless --ignore-milestone),
   - it re-checks ids, flags and links against today's content,
   - it takes a safepoint, writes every file, runs the validator, and undoes everything if anything fails,
   - it logs the run in content_pipeline/APPROVED.md so the Producer tickets the DataTable re-import.

   Changed your mind? Withdraw it (files move back into the run folder, never deleted):
   python content_pipeline/run.py unapprove <RUN_ID>

9. After approval the DataTable checks fail until the Integrator rebuilds them. The next `Run <M>`
   picks that up automatically from APPROVED.md. Then:
   python tools/validate.py

DRIFT GUARDS (automatic)
   - The writer and the critic always get the Writer GDD's pillars, tone, voice device and roster,
     plus the NPC's existing lines. The critic runs its own retrieval and uses a different model (critic_model).
   - Open Needs from STATUS.md are passed in; dialogue that rests on one must be provisional.
   - Code checks fail any row with digits in text, {player_name} without a bond, a reused flag,
     or a next_line_id / requires_flag_id / letter_id that points nowhere.

ROLLBACK
   Double-click ROLLBACK.bat in the crew folder, or:
   python tools/safepoint.py list
   python tools/safepoint.py restore <name>

CONCEPT ART PROMPTS

Generate house prompts:
   python content_pipeline/run.py art houses

Generate UI prompts:
   python content_pipeline/run.py art ui

Those prompts are saved in the run folder and never touch game content.

EASIEST OPTION ON WINDOWS
Double-click START_PIPELINE.bat and use the menu.
