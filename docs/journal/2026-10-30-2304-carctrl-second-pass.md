# carctrl.cpp second pass (chunk #83)

## Done

- `wip/Code/Control/carctrl.cpp` from 128 to 131 of the object's 138 functions matching: `ChooseModel`,
  `GenerateCarCreationCoors2` and `SlowCarDownForPedsSectorList` match (helper agents on scratch copies, merged).
- `ChooseModel`: condition operand orders from the columns (`Random < float(A) / Total && !CCheat::IsCheatActive(...)`),
  the gang and cop branches falling out to one final `return -1;` (keeps the original's cleanup-destination switch),
  `*CarRating = 13` inside the cop test's block, and two column-only fixes.
- `GenerateCarCreationCoors2`: the dot-product test written `!((bRequiredInside && DotPr > Req) || (!bRequiredInside &&
  DotPr <= Req))` (line table: `and` on 537, `or` on 538) gives the original's orr/ands/cmp. The rest only matches with
  `FindNodePointer` before the `IsRegionLoaded` test, which the DWARF contradicts: FAKEMATCH, cleanup issue #819.
- `SlowCarDownForPedsSectorList`: statement order from the inlined calls' call lines (GetColModel before DotProduct,
  `pNode = list.GetHeadPtr()` on its declaration line, `DotSide = ABS(DotProduct(...))` before the bike test) and the
  `DotSide <= CarRightSize + 0.5f && ...` operand order from the columns. The old note's MachineLICM theory was a
  consequence, not the cause.

## Learned

- Symptom files: `shared-final-return-keeps-cleanup-switch.md`, `inlined-call-lines-reorder-unrelated-statements.md`.
- `TestCollisionBetween2MovingRects`: at prologue/epilogue insertion both clamp edges are identical blocks
  (`S22 = COPY S3; S24 = COPY S26; b join`) and BranchFolder merges them; the original only shares the
  `vmov.f64 d12, d13` tail, so its two clamp blocks differed there. Columns of 3745-3775 fit `if(MinVal1 < 1.0f)` and
  `MaxVal1 -= (2.0f*W)/CrossVal;` (identical code). Unsolved.
- `CreateConvoy`: a constant or vreg `dbg.value` inserted after (or dangling before) the type load in the IR doesn't
  move a `DBG_VALUE` between the cmp and the beq; see `cmp-beq-instead-of-cbz-from-a-debug-value.md` for the
  dangling-value mechanism. Unsolved.

## Next

- `TestCollisionBetween2MovingRects`, `SteerAICarWithPhysicsFollowPath_Racing`, `CreateConvoy` (first comment); the
  four tail-call-offset functions match once those have their sizes. Then move the unit to `src/` (check
  ThisRoadObjectCouldMove's placement after FindGhostRoadHeight).
