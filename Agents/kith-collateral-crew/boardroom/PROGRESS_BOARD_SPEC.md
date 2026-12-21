# Progress board — agreed spec (18 Dec 2026, not built yet)

Isaac's decisions:
- **Where:** a private claude.ai artifact page with a shared database (`db` capability). The Producer writes rows; nobody edits the page by hand.
- **Completion %:** weighted steps per ticket: Planned 0 · lead has written contracts 10 · contracts underway 10 + 80 × (accepted ÷ total contracts) · Accepted 100. A department's % and the milestone % are the average of their tickets. Blocked doesn't lower the %; it turns the ticket red.
- **Sections:** each one expandable, and each with a short written summary of progress at its head:
  1. Milestone bar: %, tickets done / in progress / blocked, Done-when goals met.
  2. Department bars: Tech, Design, Art.
  3. Tickets in run order, each expanding to its contracts (subtasks) and their statuses.
  4. Waiting on you: open Needs, PENDING packages, Tier 3 items.
  5. Boardroom: open sessions, `LOG.md` rows, parked ideas from `IDEAS.md`.

Still to build:
1. The artifact page (load the `artifact-design` and `artifact-capabilities` skills first).
2. A script that reads `orders/<M>.md`, `jobs/open|done|results`, `STATUS.md`, `packages/` and `boardroom/`, and outputs the rows (including the summaries).
3. A line in CLAUDE.md / AGENTS.md: the Producer runs it and writes the rows to the page whenever it mirrors to Linear (ticket starts, contract closes, ticket ends, wrap-up).
