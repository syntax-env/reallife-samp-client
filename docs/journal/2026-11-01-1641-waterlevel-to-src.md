# 2026-11-01: WaterLevel builds from src/ (#193)

**Done**
- `WaterLevel.cpp` moved from `wip/` to `src/`: 58/58, `make` identical, nothing taken from the original.
- `RenderHighDetailWaterTriangle_OneLayer` matches: the four wave deltas are declared in the order they're assigned,
  `float DeltaBigWavesXDir, DeltaBigWavesYDir, DeltaSmallWavesXDir, DeltaSmallWavesYDir;` (the DWARF has them on one
  line; its listing order is the first-`dbg.value` order, not the declaration order). A sweep of the 192 declaration
  orders of the delta locals (the four wave deltas, and the pairs on lines 2836-2838) found it; only that order of the
  four matches (with either order of `StartBigWaves, StartSmallWaves`).
- `TestLineAgainstWater` matches: an empty `case 0: break;` before the outer switch's `case 1` (two lines between the
  `switch` and case 1's pQ that the inner switch doesn't have) sets greedy's spill choices: BlockMaxX keeps r1 at the
  top and the `m_aQuads` GOT value is spilled, as in the original. The list walk also moved out of `case 3` to after
  the switch, in `if (Index != -1) { while ((m_QuadsAndTrianglesList[Index] >> 14) != 0) { switch (...) { case 1:
  { ... } } Index++; } }`: the line table has case 3's last row on the `if`'s condition (1629:9, a row ours lacked)
  and the loop one level shallower than the case's statements (1631:6), and pQ in the body at the depth of a braced
  case in a switch (1637). That move alone changes no code; the empty case alone matches too.
- Moving to `src/`: `nMaskAlpha` and `aAlphaFade` are defined where the DWARF puts them (lines 4389 and 4714, before
  `RenderTransparentWater` and `RenderWakeSegment`), which puts the static `AlphaMain` before them in `.data`;
  `TempColourBuffer*` and `CameraRange*` too (2779 and 3932). `RenderFlatWaterRectangle_OneLayer` reads `WaterColor`,
  not `WaterColorDebug` (a literal-pool word `make` caught and funcdiff can't see).
- Symptoms: `empty-case-label-sets-spill-choices.md`, `if-row-before-a-loop-ends-a-case.md`,
  `same-line-declaration-order-sets-merge-phis.md`.

**Learned**
- The previous pass's "not the switch's empty cases" was wrong for this function as it stands now (`case 0` or
  `case 2` both match; `default` doesn't).
- `_OneLayer`: the DWARF's local order (the order of the first `dbg.value`s) has `DeltaSmallWavesYDir` right after
  `DeltaBigWavesYDir` (BigY, SmallY, BigX, XDirZ, SmallX, YDirZ); ours puts it after `DeltaSmallWavesXDir`. The deltas
  are computed after the X1 == X3 merge from phis (InstCombine folds the branches' subtractions into the merge
  block), so their order follows the merge block's phi order (`tools/m2rorder.py`: SmallX, BigX, SmallY, BigY, ...).
  Changing the branches' statement order breaks the sinking (1900-1920 bytes); the declaration order of the locals
  (their allocas) is what moves the phis.
- The original's X1 == X3 branch has six lines before `DeltaCoorsXDirX` (2844-2849) where the else branch has three:
  unexplained (comments, or statements that leave no code).

**Next**
- Chunk #193 is done once this merges.
- `TestLineAgainstWater`'s unexplained columns (the out-of-world `&&` at 1581:46 and 1585:75; 1569-1572's whole
  block conversions on one column, a macro) change no code; the X1 == X3 branch of `_OneLayer` has six lines before
  `DeltaCoorsXDirX` (2844-2849) where the else branch has three, also unexplained.
