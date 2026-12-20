# 2026-11-05: read the line table before calling it a tie

**Done:** `docs/decompiling.md` §4 opens with the check that solved most of the last hard arm64 functions (`Collision`,
`Gangs`, `World`, `EventHandler`, `ControllerConfig`, `Camera`, `specialfx`): count the columns, look for rows that
should or shouldn't be there, read `const N` locations as statements, and only then trace and go to the IR. §5 points
back to it. All 236 staged symptom files are folded into §4's tables, after giving six of them the
`**Symptom:**` / `**Try:**` wording `tools/foldsymptoms.py` needs. `CLAUDE.md`'s `tools/arm64link.py` row says what to
do about stale pieces.

**Corrected:** the "why isn't known" about `make -j` under a long path in the `ci-match-per-arch` entry: it's
`clang.exe`'s `MAX_PATH` limit, already in `docs/toolchain.md`.

**Learned:** a search over orders can't get past a wrong statement: `Collision`'s 1440 declaration orders were all
tried against a statement with its products' factors swapped.
