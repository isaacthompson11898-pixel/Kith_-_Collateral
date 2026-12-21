# Boardroom

Where the whole studio meets: sprint planning, new feature discussions and major decisions.
The Producer chairs and keeps the minutes. Isaac is the board: nothing discussed here happens until he resolves it.

## Who sits at the table
| Seat | Speaks for | Agent |
| --- | --- | --- |
| Technical Director | `kc-cpp-engineer`, `kc-unreal-operator`, `kc-debug` | `kc-lead-tech` |
| Design & Narrative Lead | `kc-quest-designer`, `kc-dialogue-writer`, `kc-balance-analyst`, `kc-level-builder`, `kc-design-reviewer` | `kc-lead-design` |
| Art Lead | `kc-blender-prep`, `kc-procedural-builder`, `kc-lookdev` | `kc-lead-art` |
| Scheduling (sprint sessions only) | milestone orders | `kc-planner` |
| Quality (when the topic touches a gate) | gate risk | `kc-qa-reviewer` |

Leads are the department managers: they speak on behalf of their specialists. A lead that wants a specialist's own view asks for a **consult**; the Producer calls that specialist and adds the answer under the lead's position.

## Session kinds
- `sprint`: what goes into the next milestone round. Ends in tickets for `orders/<M>.md`.
- `feature`: a new feature idea. Ends in GO (becomes a director request / ticket), PARK (stays in `IDEAS.md`) or DROP.
- `decision`: a major call (scope, tech direction, canon, tools). Ends in a `DEC-xxxx` record.

## Files
- `sessions/BR-xxxx-<slug>.md`: one per meeting, minutes in the format of `TEMPLATE.md`. Written only by the Producer, replies pasted as given.
- `LOG.md`: one line per session and its outcome (the board's decision log).
- `IDEAS.md`: the feature parking lot. Anyone may suggest a line through the Producer; Isaac picks what gets a session.

## Rules
- Board calls are **read-only** for every agent: no contracts, no records, no game files. A lead may update only its own `leads/<lead>/state.md`.
- A board outcome is a recommendation. Approval tiers still apply: Tier 2 work becomes tickets or packages after Isaac's "go"; Tier 3 items stay Tier 3.
- Positions are short (≤ 12 lines). Consults are shorter (≤ 8 lines). Two rounds at most, then the Producer summarises and Isaac decides.
- Disagreement is recorded, never smoothed over.
