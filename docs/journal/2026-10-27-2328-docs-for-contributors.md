# Docs for more contributors

## Done

- Folded the 208 files of `docs/symptoms/` into `docs/decompiling.md` §4, with its ~200 existing rows: 371 rows in
  11 families (switches and case order; conditions and branch layout; statement and store order; calls and
  inlining; loops; floats; signedness and narrow loads; bools and bitfields; registers, locals and copies; data,
  sections and link order; reading the DWARF), each with a short intro and a contents list. 23 groups of duplicates
  were merged into one row each, the others' text kept after an **Also:** in the row. A script checked that every
  file's and every old row's text is in the new table.
- `docs/symptoms/` keeps its README (new findings still go there first) and an index of the folded file names with
  their section, for the journal entries that name them. Live references (the skill, `tools/permuter.py`, three
  `wip/` comments) point at the sections now.
- `docs/workflow.md`: a Claims section (what a claim means, when it lapses, releasing one, continuing a `Part of`
  chunk from its `wip/` files); step 6 says a maintainer merges outside contributors' pull requests.
- `docs/contributing-with-agents.md`: set-up, good first tasks (the open `cleanup` issues by family, `wip/` drafts
  with one function left, unclaimed chunks), running one agent per chunk with the turn budget, verifying with
  `tools/verify-pr.sh --ref HEAD`. Linked from the README and CLAUDE.md.

## Decided

- The claim timeout (7 days without a pull request, push or comment, then ask on the issue and wait 2 days) is a
  **proposal** for the maintainer to confirm or change.
- Old journal entries keep their `docs/symptoms/<file>.md` mentions (the journal isn't edited); the README's index
  resolves them.

## Next

- Confirm or change the claim timeout.
- Fold new `docs/symptoms/` files into their family from time to time.
