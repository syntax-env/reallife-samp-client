# 2026-11-01: WaterLevel pass 3 (#193)

**Done**
- `wip/Code/Vehicles/WaterLevel.cpp`: 46/57 to 49/58 (RenderWakeSegment is new, so the unit has one more function).
- `RenderWaterFog` matches, with three fixes from the line table: the first test (`!m_bWaterFog || !m_bWaterFogScript`)
  returns without resetting `gWaterFogIndex` (only the `UnderWaterness` and zero-density exits reset it: a logic
  fix); the `fWaterFogInsideFader == 1.0f` return is inside the `> 0.0f` block (column one level deeper); the flush is
  `if (n > 0) { if (n == maxVertices) ... }` (the extra `n < 0` test of #991's journal: its column is the start of an
  `if` condition, not an `&&` operator's).
- `RenderWakeSegment` drafted from the binary and matches: four slices per segment, colours from `aAlphaFade`,
  vertices interpolated per component, texture coordinates offset by the floor of their minimum, a sine wave over
  `(x + 3072) / 32` fractions plus a time angle of `(ms & 4095) * (6.283f / 4096.0f)`; its flush test is
  `TempBufferIndicesStored >= 4090 || TempBufferVerticesStored >= 2044` (that order). It never reads `fWidthA` and
  `fWidthB`, so once it is defined, dead argument elimination passes undefined values for them at the call site in
  `RenderBoatWakes`, which then no longer keeps the widths on the stack (decompiling.md §4.4's row).
- `RenderBoatWakes` matches: the boat loop is `while (LoopBoats < 4 && (pBoat = ...[LoopBoats]) != NULL)` with
  `LoopBoats++` at the end (the original stops at the first empty slot: a logic fix); the first alpha is 0
  (`fWakeAlphaA = 0.0f; fWakeAlphaA *= 0.15f + speed * 0.01f;`: a logic fix); the camera distance is horizontal
  (`camToBoat.z = 0.0f`: a logic fix); an outer `float fade = 1.0f;` the DWARF lists; the squared length is
  assigned to `fDirnLengthTemp` in the condition (no `MagnitudeSqr` inline in the original, and the column of the
  first product fits `(fDirnLengthTemp = ...)`).
- `RenderWater` (2796 to 2812 of 2864 bytes): `else if` chains for the edge blocks (line 2176's column is an
  `else if`'s condition), Min/Max declarations one pair per line, and the last loop without BlockX/BlockY locals,
  as in the DWARF.
- `RenderHighDetailWaterTriangle`: `CVector CenterPos = CVector(...)` per the columns (no byte change).

**Learned**
- A float compared twice (`> 0`, then `== 1`) is only threaded past the second test when the second test is nested in
  the first block: `docs/symptoms/second-test-nested-in-the-first-branch.md`.
- A zeroed component or a `= 0.0f; *=` pair leaves `+ 0.0` / `* 0.0` operations (no `nsz`):
  `docs/symptoms/zeroed-component-and-zero-factor.md`.
- In `WaterLevelInitialise` the many stores of the `LoadLine` result at the top are the undefined padding words of the
  four `CRenPar` temporaries (their flow bytes are merged into a word with `bfc`), not copies of `pLine`.

**Next**
- `TestLineAgainstWater` (4 bytes: BlockMaxX in r9 instead of r1), `RenderHighDetailWaterTriangle` (4 bytes),
  `WaterLevelInitialise` (16), the `_OneLayer` renderers, `RenderFlatWaterRectangle` (84), `RenderWater` (52: the
  out-of-world range test).
