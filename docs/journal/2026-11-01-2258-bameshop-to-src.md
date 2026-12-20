# 2026-11-01: bameshop.cpp builds from src/ (28/28, #29)

## Done

- `RWMBR/SDK/world/bameshop.cpp` moved from `wip/` to `src/`: every function matches (28 of 28 in the original's
  table, was 24) and `make` is identical with the unit built from source, so chunk #29 is complete. Nothing went to
  `config/nonmatching.csv`. `TriStripFollow` keeps its FAKEMATCH loop condition (#1068).
- New symptoms: `search-best-pointer-reset-before-the-search.md`,
  `null-initialiser-on-an-unrelated-local-reorders-loop-phis.md`; `null-dbg-value-resolved-at-a-later-null-store.md`
  extended (a null resolved at a folded compare takes the register of another null in the block).

## Learned

- `BuildMeshGenerateExhaustiveTriStrip` (2680 bytes, the original 2668): the cause wasn't in the search loop's
  statements but in a value carried round the outer loop. The original zeroes r12 before the search and keeps
  `bestTri` there (`movgt r12, r11`); the DWARF's first location for `bestTri` is r12 from the store of a null
  `TriBinEntry *` to `binListArray[0].head` at the else block's start, i.e. a dangling null `dbg.value`. With
  `bestTri = NULL;` after `bestLength = -0x7FFFFFFF - 1;` the function has the original's size, the zero constant of
  the caller's set-up is kept in fp throughout as in the original, and `TriStripMeshGenerate` and
  `ExhaustiveIgnoreWinding` match (their calls reach the later statics). The two `movs` before the search then came
  out swapped; `buildStrip = NULL;` after the final frees fixed that, and is what the original's `buildStrip`
  location at the caller's `+0x8c6` (r6, a block that only materialises a null strip pointer) says.
- Comparing every local's location list between the original and ours (`llvm-dwarfdump --name=F --show-children`,
  addresses relative to the function) was the quickest guide: after these changes both generators' lists are
  identical to the original's but for `cacheOffset` (below). The same pass found `stripPtr = NULL;` at the end of
  both free loops (`stripPtr`'s last range is the register of the `strip = NULL` store), `revBuildStrip = NULL;` and
  `buildStrip = NULL;` in `TriStripStripTris` too (its frees have the same line gaps, 1393-1395 and 1399-1402),
  `bestOffset = 0;` at the top of `TriStripStripTris`'s while body (its `const 0` range starts at the loop header,
  not the preheader), and `length = TriStripFollow(...); length = (length + 1) - (buildStrip->stripLen -
  (length + 1));` (the original has no location for the call's result and one for the score from `+0x4a4`; the
  subtraction and the addition share column 60, which InstCombine's `X - (Y - X)` to `X + (X - Y)` gives).
- `RpBuildMeshGenerateTrivialTriStrip` (two IV registers swapped): permuting the four loop phis by IR surgery showed
  it matches whenever `numStrips`' phi comes before `meshTriangles`'. `tools/m2rorder.py --search` listed the alloca
  changes that give that order; the only one the DWARF allows is a second store to `result`:
  `RpMeshHeader *result = NULL;` (invisible in the DWARF, like `outMeshInfo`'s).
- Moving to `src/` needed nothing else: the statics (`MeshopStatic`) are already in DWARF order and `make` was
  identical at once.

## Unexplained

- `TriStripMeshGenerate`'s `cacheOffset` has the if-chain's value (`+0x66c..+0x6aa`) in ours; the original gives that
  range to `bestOffset` and none to `cacheOffset`. `cacheOffset = bestOffset; bestOffset = cacheOffset;` reproduces
  the original's location lists exactly (no code change) but isn't a plausible source; moving `cacheOffset =` into the
  `if (preprocess)` branch changes the code. Only the DWARF differs, and the build takes it from the piece.
- The columns of the score: the `+ 1` is at 1590:43 and the subtraction at 1590:60, with `(buildStrip->stripLen` at
  column 33 of line 1591; `length = (length + 1) -` at four-space depth 7 would put the `+` at 46, so the original's
  text on line 1590 differs (the code doesn't).

## Next

- Chunk #29 is done. The FAKEMATCH in `TriStripFollow` stays open as #1068.
