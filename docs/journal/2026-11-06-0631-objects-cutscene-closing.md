# Closing pass: CutsceneMgr_overlay, MemoryHeap, Objects (part)

**Done.** #2321 (merged) closed #1588: CutsceneMgr_overlay's `LS_*` (a function-local enum), `SPECIAL_*`,
`g_iPreFadeOutTime`, `ABA_FLAG_*`, and the DWARF's locals; MemoryHeap's locals. This PR does Projectile.cpp,
CutsceneObject.cpp and ProcObjects.cpp to a clean `cuenums` and `dwcmp` (hints aside), and part of Object.cpp.

**Learned.**
- A leftover `#define` with an enumerator's name (CutsceneObject.h's `CUTSCENE_OBJECT 4`) keeps the enum out of the
  unit's DWARF: `cuenums` lists the enum "only in the original" although the code spells the name. Grep for the name
  in the headers before hunting the expression.
- The line table's column tells an inlined accessor from the member: the original's `CProjectile` constructor and
  `SetCutsceneAnim` write `m_fMass = ...` and read `m_pRwObject` directly (columns on the `=` and on the member name,
  no inlined subroutine), where ours used `SetMass()`/`GetRwObject()`.
- `CMaths::Min(MIN(a, b), c)` (an extra inlined `Min`) and `MIN(MIN(a, b), c)` (different bytes) both miss; the
  original is `x = MIN(a, b); x = MIN(x, c);` on two lines (`ProcSurfaceInfo_c::AddObjects`, lines 377-383).
- After `make` reports a mismatch, it lists every unit whose own copy of a COMDAT template differs (savegame and
  task `Serialize`s, here): noise; the unit to look at is the one you changed.
- `/tmp` has a per-user quota shared by every agent: extracting a source tree there (`git archive`) hit it. Use the
  worktree's `build/` for such copies.
