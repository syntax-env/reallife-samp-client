# A `case` local without braces lives in the switch's block

Family: 4.11

**Symptom:** `tools/dwcmp.py --scopes` reports `nest!` on a `switch`: one of the original's blocks encloses the
locals of every other case's block, and a local of one case (`UInt16 VarIndex`, `RwTexDictionary *pTxd`) sits in
that outer block rather than in a block of its own. Ours opens `case X: { ... }` for it and the blocks come out as
siblings.

**Try:** declare it in the case without braces, and without an initialiser (C++ won't let later cases jump past an
initialised one): `case COMMAND_SET_TIMER_BEEP_COUNTDOWN_TIME: UInt16 VarIndex; ...` (`script11.cpp`), `RwTexDictionary
*pTxd;` in `script4.cpp`. The local then belongs to the switch body's block, which encloses the other cases' braced
blocks, as in the original. Several vehicle units had the same shape: case locals that the original keeps in the
switch's block.

Sources: `docs/journal/2026-11-29-2341-dwarf-control-scripts-entryexits-shopping.md`,
`2026-11-29-2336-dwarf-vehicles-core.md`.
