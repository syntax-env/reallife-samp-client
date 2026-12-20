# 2026-10-31: TaskPlayer's last two functions drafted

**Done:** chunk #177: drafted the two functions of `wip/Code/Task/TaskPlayer.cpp` that had no draft, from the binary
(Hex-Rays output of a copy of an existing IDA database, then the line table and `tools/locals.py`), and fixed
ProcessSwimAnims' first difference. 30 of 37 compiled functions match (the two new drafts don't yet).

- `CTaskSimpleSwim::ProcessControlInput` (2712 bytes): 2720 bytes, idiff 0.977, `tools/dwcmp.py` agrees on every local.
  The case blocks follow the line table: a `switch (m_nSwimState)` (1958) with SWIM_DIVE, SWIM_UNDERWATER (keyboard
  and stick branches, then the dive-angle clamp and sprint) and IDLE/BREAST/CRAWL; `vec2DStickVector.x` holds the
  heading error in the keyboard branches (`-(desired - current)`, 1982 and 2132: no local in the DWARF).
- `CTaskSimplePlayerOnFoot::ProcessPlayerWeapon` (5364 bytes): 5352 bytes, idiff 0.45 (mostly registers). The
  stealth-kill body sits after the attack-combo chain in the line table (383-412 after 339-372), so the draft routes
  it through `nAttackCombo == -1` (unconfirmed).
- `ProcessSwimAnims`: `m_loaded != true` (the `cmp #1`, as #834) fixed its first difference; the predicated
  `RegisterReference` call is left.

**Learned:** the clamp shape in `clamp-max-of-min-macro-gives-flag-selects.md`. Columns in this file follow the
`if(`/`if (` and tab rules of the brief only loosely (several loads one column left of their member names), so they
were used for depth, not exact operand positions.

**Next:** ProcessControlInput's dive-angle clamp (2054) and the hoisted `m_fDiveSurfaceSpeed` load in the stick branch
(2036-2040); ProcessPlayerWeapon's structure against the line table (lines 184-897) section by section.
