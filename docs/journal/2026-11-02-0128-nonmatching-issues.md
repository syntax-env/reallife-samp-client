# One issue per object in nonmatching.csv

## Done

- `config/nonmatching.csv` had 77 rows over 65 objects and almost nothing tracking them: only one row named an issue
  (#1153, a cleanup issue), and 59 of the 60 chunks their units came from were closed (a chunk closes once its units
  build from `src/`). User decision (2026-11-02): one issue per object, labelled `nonmatching`.
- New `tools/nonmatching.py`: lists each object with rows and its issue, the objects with no open issue, and the open
  issues whose object has no rows left; `--create` opens the missing ones (and the label), titled
  `Nonmatching: <source>`, with each function (demangled, with its mangled name) and its note, the object and the
  chunk it came from. Run once: #1188-#1252.
- `tools/claims.py` lists nonmatching issues with the chunks (claimed, stale, `--available`); `tools/release.py N` on
  one posts the object's rows left with their notes.
- `docs/workflow.md` (Claims, Done), `docs/contributing-with-agents.md`, the decompile-unit skill and `CLAUDE.md`
  say when to open one and how to work one.

## Next

- New rows need their issue: run `tools/nonmatching.py --create` after a pull request that adds an object's first
  row merges, and close an issue (`Closes #N`) when its object's last row goes. CI doesn't check this yet; a check in
  `verify.yml` would need a token to read issues.
