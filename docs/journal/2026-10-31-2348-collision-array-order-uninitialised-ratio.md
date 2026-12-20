# Collision: TestLineBox_DW and CameraConeCastVsWorldCollision match (chunk #81); DrawStandardMenus traced (#56)

## Done

- `wip/Code/Collision/Collision.cpp`: 58 to 60 of 61 functions.
  - `CCollision::TestLineBox_DW` (same size, one `vmul` operand swap): the DWARF's inlined `operator-` calls sit on
    lines 2208-2211, one array element each, and their ranges say which subtraction each is: `d[4] = {max - start,
    start - min, max - end, end - min}` (the draft had the last three in another order, with the indices that read
    them renamed). That order makes `line.m_vecEnd`'s loads consecutive, so Reassociate ranks `r` with `rd.z` and
    keeps `rd.z * r`. The `s`/`e` masks then follow the columns (terms in `p[]` index order).
  - `CCollision::CameraConeCastVsWorldCollision` (4 bytes short, registers): `float ratio;` uninitialised. The
    original's location list for `ratio` has no initial constant range; the initialiser was ours. Also from the
    columns, no byte change: `ratio = lowest + delta * 0.5f;` and `} while ((delta = highest - lowest) > lim);`.

## Learned

- `docs/symptoms/array-element-order-from-inlined-call-lines.md`, `local-without-an-initial-constant-range-is-uninitialised.md`.
- Diagnosing CameraConeCast: IR surgery (swapping the two pointer `select`s) got 0.70 to 0.89, `tools/m2rorder.py
  --search` said "one more quick-path alloca before `delta`", and a `float dummy` there reproduced it, which pointed at
  a quick-path change; the location lists (first range constant or not) then named the local.
- `CMenuManager::DrawStandardMenus` (#56, nothing committed): the regalloc trace (`cc-debug.sh -mllvm
  -debug-only=regalloc`) shows `this` dequeued first (whole-function range) and taking `r4`; `OptionLoop` (rGPR,
  weight 4.84e-3) can't evict it (7.94e-3). For the original's `this` in `r8` and `OptionLoop` in `r4`, `OptionLoop`
  (or a split piece of it) must outweigh `this` and evict it under the cost-1 check for `r8`. Single extreme branch
  weights on each of the 121 conditional branches (IR `!prof` sweep) never flipped it. The original also
  rematerialises the CRGBA alpha `0xff` where ours keeps it in `r6` for the whole loop, and spills `OptionLoop` around
  the save-slot block, so its register pressure there is higher.
- DrawStandardMenus' location lists differ from ours (`llvm-dwarfdump`), unexplained so far: `OptionHighlighted` is
  const 1 from the function's start and const 0 from just after the `m_EditingControlOptions` load (line 997 is an
  `if (` at depth 2: `if (m_EditingControlOptions)` with a constant assignment, not the draft's
  `OptionHighlighted = m_EditingControlOptions`); `starting_count` has no location at all; `xbound` and `y_pos` start
  at const 0 at their block, and `y_pos` is 95 (0x5f) for the music slider and 125 (0x7d) after, so the sliders'
  `StretchY(95.0f)`/`StretchY(125.0f)` are `StretchY(y_pos)`. None of these changed the bytes on their own.

## Next

- `ProcessColModels` (6240/6340): the location lists disagree too (`bCollided` const 0 from the start, one 1/0
  range fewer than ours; `fDistanceSqr`/`fSuspensionDistSqr`/`fCollisionDistSqr` first set in the reverse order).
- DrawStandardMenus: rewrite the `CurrentScreen == 39` block and the sliders from the line table (997-1001,
  1619-1700) and check the location lists again.
