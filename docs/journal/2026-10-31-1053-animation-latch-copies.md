# 2026-10-31: Code/Animation (2/3) deep dive: per-path latch copies and a hoisted !isFacial

Deep dive on the last functions of chunk #119 (`wip/Code/Animation/AnimManager.cpp`, `RpAnimBlendClump.cpp`). Nothing
new matches; the chunk stays open.

## Done

- `RpAnimBlendClump.cpp`: every function's locals now agree with the DWARF (`tools/dwcmp.py` is clean): `animName` in
  the skinned frame callbacks, `pFrameDataArray` in `RpAnimBlendClumpInitNonSkinned`, `pNextLink` in
  `RpAnimBlendGetNextAssociation`, no `pAnimBlendClump` local in `RpAnimBlendClumpIsInitialized`, no `pAnim` in the
  `_N` getters, and `RpAnimBlendClumpGetFirstAssociation` as a while loop with the DWARF's `pAnim` (line 745). The
  code is unchanged (34 of 37 with `funcdiff`).
- Both drafts' first comments say what was learned (below).

## Learned

- **GetMainAssociation / GetMainPartialAssociation**: the original gives each update path its own copy of the loop
  latch (`pList->pNext`, the exit test), so ARM's if-converter never sees the update block as a triangle; ours shares
  one latch and predicates the update (`itt gt`). IR surgery: `!prof` weights on the update branch (1:2, 2:1, 49:51),
  the IR block order and the fcmp's polarity change nothing, so it isn't the if-converter's cost model. Writing the
  advance in each path reproduces it: `if (!A || B <= HighestVal) { pList = pList->pNext; continue; }` then the
  update and `pList = pList->pNext;` matches GetMainPartialAssociation byte for byte, and the same `continue` at the
  end of both of GetMainAssociation's update blocks gives its size (idiff 0.839, float registers left). Not used: the
  line table has no room for the extra statements, and the draft's shape fits it line for line. The condition's
  column (656:8) is one before the macro's (656:9), so the original has a leading `!` or `(` the draft lacks.
- **BlendAnimation(RpClump *, AssocGroupId, ...)**: IR surgery found the whole difference: the original's IR
  computes `!isFacial` (`icmp sgt i16 flags, -1`, InstCombine's form of a `not` folded into the compare) and branches
  to the blend body on `!isFacial != facial bit`; ours keeps `isFacial` (`icmp slt`) and branches to the latch. The
  DWARF's `blendOut` (bool8, line 539; location 1 at the `!isFacial` computation, 0 from the `teq`) is reproduced
  exactly by `bool8 blendOut = true; if (facial != isFacial) blendOut = false;` with `if (blendOut)` or
  `if (!blendOut) continue;` (our DBG_VALUEs land on the same instructions), so the shape is likely right, but every
  such form gives 524 bytes (of 544): the block keeps the else-if's merge block apart, the loop header's phi gets its
  incoming blocks in another order and the latch is laid out before the facial test. About 50 spellings tried (test
  operands and negations, `^`, ternaries, do/while(0) with `break`, `goto`, flag split across blocks). The columns put
  the facial test two levels below the else-if (536:11, 567:8): something at line 538 opens blendOut's block, and
  lines 540-566 left no code.
- `tools/dwcmp.py`'s `inlined-missing` also finds locals of inline helpers that only exist in the callers' inlined
  copies (used for chunk #158's `ComputeEntityBoundingBoxSegmentPlanesUncached`).

## Next

- GetMain*: find a source shape with the draft's lines that still gives per-path latch copies (pre-RA tail
  duplication? the `-print-after-all` dumps around "Tail Duplication" and "If Converter" are the place to look).
- BlendAnimation: find what at line 538 opens the block and keeps the merge block folded; LoadAnimFile is still the
  unit's other blocker (4 bytes, spill slots).
