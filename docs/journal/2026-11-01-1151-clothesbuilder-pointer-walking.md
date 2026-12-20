# 2026-11-01: ClothesBuilder.cpp pass 4: rule parser, pointer-walking blend loops (#147)

## Done

`wip/Code/Clothes/ClothesBuilder.cpp` from 29 to 32 of 37 matching functions (original compiler).

- **`PreprocessClothesDesc`** matches (1416 to 1428). The rule list is read with `i++` (the line table's extra
  column two or three characters after each `[`): `int32 rule = CClothes::ms_clothesRules[i++];`, then each case
  reads its operands with `[i++]`. IGNORE_ADD/EXCLUSIVE_ADD read their operand inside the found branch, so a full
  ignore list advances `i` by one only (a logic fix: the draft always skipped two). The cases are in source order
  (IGNORE_ADD, IGNORE_REMOVE, EXCLUSIVE_ADD, EXCLUSIVE_REMOVE, CUTSCENE_REPLACE, CLOTHES_REPLACE, CLOTHES_TEXTURE,
  HIDE_CLOTHES). In the second switch the cutscene test is two nested ifs (lines 506/508 at two depths) and the
  hands test is `if (comp != CLOTHES_HANDS) { ... } else SetModel(...)` (the texture block's lines come first).
  Symptom: `docs/symptoms/rule-list-parsed-with-postincrement-reads.md`.
- **`CopyGeometry`** (548 to 504) and the **3-name `BlendGeometry`** (4148 to 4152) match: every mt* pointer is
  walked (`->` accesses; the 3-name loop's 15 increment lines, 1403-1417, are 5 arrays × 3 in declaration order),
  `AddBoneWeight(&boneWeights[0], &boneIndices[0], mtVertexWeights[0]->w0*r1, mtBoneIndices[0]->b0)` (the member
  columns, and `1373:51`/`:78`, the loads of the array slots, fix the argument lengths), and the per-element copy is
  `(&(mtBoneIndices[0]->b0))[j]` (28- and 30-character left-hand sides). Logic fixes in the 3-name one: it zeroes
  `boneWeights[0..4]` and sums `[0..3]` (the draft had `[3]` twice and skipped `[2]`; the original's `vst1` and
  `vldr`s at sp+24..40 say otherwise) and zeroes `boneIndices[0..3]` in a line of its own (1368, one word store).
  `AddBoneWeight` is `inline`, not `static` (DW_AT_external, no symbol). Symptom:
  `docs/symptoms/pointer-arrays-walked-with-increments-at-the-loop-end.md`.
- `PlaceTextureOnTopOfTexture`'s clamps are `MIN` (the DWARF has no inlined `CMaths::Min`); same bytes.
- `src/RWMBR/SDK/world/bageomet.h`: `RpGeometryGetNumVertices` macro (the `for` lines' load is at the macro's
  column, 13).

## Learned

- **LICM's alias-set saturation decides whether small pointer arrays stay in memory.** Over 250 pointers in
  may-alias sets (`-alias-set-saturation-threshold`) and LICM promotes nothing; with `-fno-strict-aliasing` and
  CaptureTracking's 20-use limit, an array with many uses counts as captured, so stores through its pointers clobber
  it (reloads after each store). The 3-name BlendGeometry is just over the threshold, the 2-name one under it. Lowering
  the threshold on the draft (`-mllvm -alias-set-saturation-threshold=230`) told which side the original was on.
- The draft's `boneWeights[3]` twice was a logic slip the per-line instruction counts didn't show; the stack offsets
  of the loads did.

## Left

- 2-name `BlendGeometry` (2628/2732, ratio 0.87): the original computes the bone pointer once (r8 = base + 4i, before
  the first AddBoneWeight's test) and keeps the weights base in r4 with `i` spilled; ours folds base + 4i into the
  first uses' addressing modes and keeps `i` in r8. LSR's search space is too complex (23 uses).
- `BlendTextures` (×3): LSR, as before; the DWARF's `pSrcPixels2`/`pDestPixels2` copies are still missing.
- `ConstructGeometryAndSkinArrays` (same size): the ppWeights spill.
- `WorkOutRatios`: no inlined `CMaths::Max/Min` in the original, but macros call `CStats::GetStatValue` twice.

## Next

The 2-name BlendGeometry: compare `-debug-only=loop-reduce` of the 2- and 3-name loops (the 3-name one matches) to
see which use makes the bone pointer a Basic use in the original.
