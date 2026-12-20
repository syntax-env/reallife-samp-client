# 2026-11-05: intent and naming waves 13-17, and the tools they needed

A coordinating session ran parallel agents over the `Clean up for intent`, `Name constants` and FAKEMATCH `cleanup`
issues, one area each, after the last arm64 rows went (`config/nonmatching-arm64.csv` is empty, as are `wip/` and
`config/nonmatching.csv`: every unit with code builds from `src/` on both architectures).

## Done

- Five waves of intent/naming agents, about 60 pull requests in all. Every one leaves both builds byte-identical and
  adds no `tools/dwcmp.py -a --types` difference (many remove some: locals renamed or declared as the DWARF has them). Most issues got a naming pass first and an intent read after.
  Each agent posted a `Released.` comment on what it left.
- Tools: anonymous enums in `tools/dwarf2h.py` (#2115); `vtables.py`/`virtcheck.py` on arm64 and actually checking
  under `clang.exe` (#2131); an exact arm64 IR round trip through LLVM's `opt`/`llc` (#2128); `tools/cuenums.py`
  (#2220, open), which compares a unit's enums and named constants with the original's compile unit.
- The debug compiler (`tools/build-debug-clang.sh`) rebuilt with ARM and AArch64, `opt` and `llc`, so
  `tools/cc-debug.sh --arch arm64` and the arm64 `--ir` path work directly.
- FAKEMATCH cleanup: #1961 and #2066 solved (#2120); #1962's cast placed where the line table puts it, its remaining
  workaround traced to EarlyCSE (#2150, `docs/symptoms/early-sign-extension-from-a-dead-int-read.md`); #1068 traced
  to mem2reg's phi order on arm64 (its comments).

## Learned

- **The DWARF had names the generated headers didn't show.** Menu screens, zone states, mirror types, `ObjectCreatedBy`,
  ped frames, skidmark states, sound IDs within a bank, the `PEDIK_*` flags, `ABA_FLAG_*`: each had been noted as
  "not in the DWARF", and each was an anonymous enum (or a named constant) that `dwarf2h.py` dropped until #2115.
- **Compare each unit's enum list with its original's.** An enum in the original's compile unit and not in ours is a
  value we still write as a number; one only in ours is a name the original didn't use. It found most of these waves'
  names, and wrong names of ours: `TASK_PRIMARY_*` (the DWARF's `TASK_PRIORITY_*`), `UNKNOWN_CHAR` (`REPLAY_CHAR`),
  `GAME_OBJECT` = 1 (the DWARF's 5), the CLEANUP values, two RenderWare error codes, Physical.cpp's spark constants
  named on each other's values. `case` labels don't put an enum into the DWARF, only expressions do (#2153's journal).
- **Our invented enums cost DWARF.** An enum we made up adds a type the original's units lack; several became
  `#define`s with the same names (#2231 and others). The same goes for a name in a unit whose CU lacks the enum: leave
  the number with a comment.
- **Merges conflict in the shared headers, not in the units.** Two areas adding the same enum to one header collided
  twice (`hud.h`, `onsctime.h`); identical hunks merge cleanly, different spellings don't. A rename on main
  (`TASK_PRIORITY_*`) broke an open pull request that still used the old name (#2125, fixed by a merge).
- **Claude Code's sandbox can leave `.git/config.lock` behind** (empty, read-only) after a git command that writes the
  config; it blocks every worktree's config writes until removed (now a gotcha in `CLAUDE.md`).
- **The review queue sets the pace.** With 25-30 of these pull requests open, most remaining issues touched files in
  them, and work had to be chosen by which files no open pull request changes.

## Decided

- Names come from the DWARF first; where it has none, ours are marked `name ours, not the original's (unconfirmed)`.
  Vehicle/ped/object model IDs stay numbers until the maintainer decides how to name them.
- An enum we invented, or one the unit's original compile unit lacks, is spelled as a `#define` (or the number).

## Next

- The open intent/naming pull requests; then the issues' `Released.` comments list what each unit still needs (most:
  a full line-by-line read).
- Pending on merges: the float-stat, menu and message enums (#2117), `GAMESTATE_*` (#2125), the `STRINFO_*` rename of
  `Streaming.h`'s status enum (#2195, #2213), Camera.cpp's tweak floats, and moving `CAutoPilot`/`CPickup`/
  `CTaskManager`/`CPointLights` enums into the classes the original nests them in.
- `tools/cuenums.py` over the whole tree (once #2220 merges) as the naming work list.

**Corrected (2026-11-06):** #1962's remaining workaround wasn't EarlyCSE's: see
`docs/journal/2026-11-06-0247-fakematch-1962-float-casts.md`, and
`docs/symptoms/explicit-float-cast-of-a-narrow-int.md` for the symptom named above.
