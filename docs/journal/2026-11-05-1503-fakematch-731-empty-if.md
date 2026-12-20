# 2026-11-05: #731: the dead read is likelier an empty `if`

**Done**

- `ProcessPlayerVehicleEngine` and `ProcessPlayerBicycle`: the discarded `(void)(m_DummySlot != -1);` became
  `if (m_DummySlot == -1) { }`. Same bytes on both builds. The FAKEMATCH stays, because the test is a guess.
- `ProcessPlayerVehicleEngine`: `fFreq = 1.0f`, `fVol = -100.0f` and `bBackwards = FALSE` at their declarations, as
  `tools/dwcmp.py --loclists` shows (`=0x3f800000`, `=0xc2c80000`, `const=0`). Code unchanged, location lists now agree.

**Learned**

- An empty `if (c) { }` keeps its compare through the first SimplifyCFG (`-print-after-all`), so EarlyCSE treats it
  as the discarded read. §4.4 and the source comments said it was dropped; only `?:` and `if (c) { } else { }` are
  (their compare is gone after that pass). Corrected in `docs/decompiling.md`.
- It fits the evidence better than an assertion macro: lines 8219-8223 and 2489-2499 have no code, and
  `CEventKnockOffBike::CalcForcesAndAnims` already has an `if` whose body compiled to nothing.
- Also matching: `__builtin_assume(c)`, `(void)__builtin_expect(c, 1)`, `do { ... } while (0)` around the `if`, and an
  empty non-static inline taking the slot as an `int`, `float` or `bool` (the `sext` keeps the load alive to the
  post-inline EarlyCSE). As an `Int16`, or `static` (DeadArgElim drops the argument), it doesn't. Nor does
  `if (c) EmptyInline();` (the arm's blocks are still there at that EarlyCSE, and the join ends the load's generation).
- These can't be told apart: their line tables are the same, none leaves a DIE, and a call to
  `DoesBankSlotContainThisBank(m_DummySlot, m_DummyEngineBank)` (the right load order) doesn't work: the inliner
  deletes the dead call and its `Int16` arguments' loads die first.
- No method in this unit's armv7 DWARF looks like an empty helper that could take the slot, and none of the file's
  279 constants is about slots, so no constant names the test. (41 of them are in the original's DWARF but not ours.)
- `(void)(SoundLengthMs > 0);` (#1962) also matches as `if (SoundLengthMs > 0) { }` on both builds (not changed).

**Next**

- The maintainer decides whether the empty `if` is good enough to drop #731's tag. #1962 could take the same form.
