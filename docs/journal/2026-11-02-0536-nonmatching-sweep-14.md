# Nonmatching sweep 14: World's ProcessLineOfSight matches, notes on ControllerConfig and Camera

## Done

- **#1204 World.cpp**: `CWorld::ProcessLineOfSight` matches, and World.cpp has no rows left. Each half of the
  diagonal case recomputes `StartTileX`, `EndTileX`, `CurrentYTile` and `LastYTile` from the vectors
  (`CMaths::Floor(vecStart.x / 50.0f + 60.0f)` ...) instead of copying `nStartX` .... `GetIsLineOfSightClear` has
  the same lines and now uses the same shape (it matches either way). The `YWithThisX` lines in the X loops are
  written `(... - vecStart.x) * DiCo`, as the columns show (`*` at 79).
- **#1199 Camera.cpp**: `Process_FollowCar_SA`'s `nType` and `fHeadingBeta` location lists now match the original's.
  `nType` is `= 0` at its declaration, with no final `else nType = 0;`. `fHeadingBeta` is `= 0.0f`, with an `else`
  that sets `fTargetBeta`. The bytes are the same, so the row stays, with a new note.
- **#1200 ControllerConfig.cpp**: the note now says what decides the `orrs` operand order (below). The row stays.

## Learned

- `ProcessLineOfSight`'s swapped `vmul` came from Reassociate's ranks. The function's `float fRatio = 1.0f;`
  (address-taken) is a store between the first loads of `vecStart`/`vecEnd` and the diagonal branch, so EarlyCSE
  can't reuse them. The branch reloads them, and `DiCo` (hoisted from both halves) ranks above the tile term built
  from `nStartX`. When the half recomputes the tile with its own `floorf` call, that call (and the term) rank above
  `DiCo`, and GVN merges the calls after Reassociate. An empty loop before the line gives the same bytes, which is
  how the rank theory was tested. `docs/symptoms/local-copied-from-an-earlier-value-instead-of-recomputed.md`.
- The original's `ProcessLineOfSight` has no line row for its final `return fRatio < 1.0f;` (ours does). So each
  branch probably returns on its own and the returns are tail-merged. The 869/894/923 `if`s are at one tab
  (condition column 6), not `else if`s. Rewriting it that way doesn't change the bytes, and it isn't done here.
  **Unconfirmed**.
- `AffectPadFromKeyBoard`: Reassociate puts the `i1` `or` of the inlined `IsActive` in rank order, and `n`'s load
  comes first in the block, so it's `or(n, p)` whatever the source. That holds even where InstCombine first builds
  `or(p, n)` from SimplifyCFG's select (`ProcessKeyDown = !IsActive()`: `select n==0, p!=0, true`, then
  `or (not ...)`, swapped by complexity). With `if (!IsActive()) ProcessKeyDown = true;`, JumpThreading's
  `TryToUnfoldSelectInCurrBB` first unfolds the `!` select, and SimplifyCFG's FoldBranchToCommonDest builds the
  `or`. In the original the `or` must be built after Reassociate (the diamond still branchy then), or with
  `pendingScreen` loaded in an earlier block. Tried and unchanged: 13 caller shapes and 5 `IsActive` forms (`> 0`,
  multi-line, `|| pendingScreen`, explicit `inline`, if/return). script4's `!IsActive()` case gives `orrs r0, r1`
  in both builds, but that's the two-address form, so it says nothing about the operand order.
- `Process_FollowCar_SA` is closer than its old note said: idiff 0.998, 4 instructions only in the original and 3
  only in ours. The original loads `Beta` (line 4336) into s19 right after s19's last use, ours into s25 earlier,
  though our IR has the load in the same place. Our frame is 8 bytes larger (0x90 against 0x88), which shifts every
  slot from `vecTargetCoords` up. This is register allocation, not a missing statement. `fStickX` (4424) has no
  location in the original, and `bTopCast` none either. An uninitialised `bTopCast` gives it a `const_value`, so
  that isn't the shape.

## Next

- `ProcessLineOfSight`'s early-return structure (line-table evidence, no byte change).
- `AffectPadFromKeyBoard`: find what keeps the `IsActive` diamond branchy until after Reassociate (a second use of
  the phi, or a non-speculatable load).
- `Process_FollowCar_SA`: the 8-byte frame difference. Find which value ours spills that the original doesn't
  (`tools/dwcmp.py --frame`, `-debug-only=regalloc` with `tools/cc-debug.sh`).
