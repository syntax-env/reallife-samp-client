# 2026-11-01: ClothesBuilder.cpp builds from src/ (#147)

## Done

`Code/Clothes/ClothesBuilder.cpp` moved from `wip/` to `src/`: 36 of 37 functions match, `make` is identical, and
`ConstructGeometryAndSkinArrays` (same size) is in `config/nonmatching.csv`. That completes chunk #147.

- **2-name `BlendGeometry`** (2628 to 2732): the weights are zeroed one store per line in index order, not with a
  chained assignment (both versions; the 3-name one also zeroes `boneIndices[0..3]` that way). With the chain the
  last store is `boneWeights[0]`, EarlyCSE forwards it into the first inlined `AddBoneWeight`'s test, the first call
  collapses before InstCombine runs, the `mtBoneIndices[0]->b0` load and its address sink into the call's block, and
  LSR expands the bone pointer there: other registers all over the loop. The memset's row (the second store in
  program order, MemCpyOpt's `TheStores[0]`) is on the `[1]` line in the original (1491:18, 1363:18, 1368:18).
  Symptom: `docs/symptoms/zeroing-store-order-decides-early-store-forwarding.md`.
- **`BlendTextures`** (all three): the DWARF's `pSrcPixels2`/`pDestPixels2` (and `pSrc2Pixels2`, `pTattooPixels2`) are
  copies of the locked pointers walked with `+= 4` at the end of the loop; the accesses are `p2[k]`. Indexed, LSR's
  search space is too complex and the narrowing drops the scaled formulae the original uses. The 6-argument one picks
  `pSrc2Pixels` with `pSrc == pSrc2 ? pSrcPixels : RwRasterLock(...)` (the line's columns: condition at 23, the call
  at 52). The 7-argument one fills `tattooColour` field by field and blends with
  `destColour.red += ((tattooColour.red - destColour.red) * alpha / 255.0f)` (columns 18, 22, 23, 40, 58, 60, 66),
  `uint8 alpha = tattooColour.alpha` declared in the loop body. Symptoms:
  `docs/symptoms/pixel-pointer-copies-walked-in-the-loop.md`, `docs/symptoms/field-loads-at-their-use-columns.md`.
- **`ConstructTextures`**: the accessories are five spelled-out blocks (the DWARF's five inlined
  `PutOnClothes`/`AddPlayerTexture` pairs at 1189-1216), `legsTxdIndex`/`faceTxdIndex`/`feetTxdIndex` declared after
  the tattoo loop, the other locals at their first assignments (dwcmp clean; same bytes).
- `WorkOutRatios` keeps its `CMaths::Max`/`Min` clamps as a FAKEMATCH (#1083, with the line table's reading of the
  original); written as the line table says, LLVM folds the `fatStat < 0.0f` test the original keeps.

## Learned

- MemCpyOpt's memset takes the location of the second store it merged, so a merged zeroing's column tells the
  stores' order (and so whether EarlyCSE can forward the last one into what follows).
- A pointer local whose DWARF location is another local's register for the whole function can still be a walked
  pointer: LSR drops the loop's `dbg.value`s and the initial location lasts until the register is clobbered.
- Byte loads whose rows are a local's later use columns: the fields were filled one by one and the loads moved to
  their uses.

## Left

- `ConstructGeometryAndSkinArrays` (nonmatching.csv): the original spills `ppWeights` in the entry block and its
  DWARF has no stack location for it; ours keeps it in ip over the first loop. The spilled value may be a copy
  (a cast) rather than the parameter's own register.
- #1083: `WorkOutRatios`' clamps.
- Unexplained columns: the pixel loads' rows sit at one column per array (dest 23, src 22) whatever the channel's
  name, and the first channel's store `=` is 4 columns left of the others' (15- against 19-character left-hand
  sides, `*(pDestPixels2)` against `*(pDestPixels2 + 1)` would fit); same bytes either way.
