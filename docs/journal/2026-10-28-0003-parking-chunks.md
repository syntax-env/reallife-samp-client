# Parking chunks

## Done

- `tools/release.py N [--note] [--post]`: releases a chunk claim with a comment saying where each unit stands
  (built from `src/` with its `nonmatching.csv` functions, a `wip/` draft with its first comment and matching count,
  or not started), so the next person can claim it at once.
- `tools/claims.py --available`: the open chunks nobody holds, parked ones first.
- docs/workflow.md#claims, the skill (step 9) and docs/contributing-with-agents.md: whoever stops a chunk with work
  left (a snag, out of turns, moving on) parks it after its last pull request merges; the 7-day stale rule is only
  the backstop.

## Decided

- Parking replaces waiting on the stale rule for work that's knowingly stopped (user decision, 2026-10-28).

## Next

- Park the chunks the maintainer's agents have moved on from.
