# 2026-11-02: FAKEMATCH cleanup batch B2, RenderWare (#1068, #798)

## Done

- #1068 (`TriStripFollow`, `src/RWMBR/SDK/world/bameshop.cpp`): closer to the evidence, FAKEMATCH kept. The turn
  is now `if (!otherIsLast) { turnResult = TRUE; } if (turnResult) { if (odd) ... else ... }`, and the turn path
  resets `nextIsLast = otherIsLast` (paired with `nextEdge = otherEdge`) instead of `nextIsLast = FALSE`. Still
  596/596 bytes; turnResult's location list is now the original's exactly (=0 from +0x19a, =1 from +0x206).
  `tools/dwcmp.py --loclists --scopes --inlined --types --frame` is clean.
- #798 (`_rpGeometryNativeRead`, `src/RWMBR/SDK/world/pipe/p2/mbr/native.cpp`): not solved, FAKEMATCH kept with
  tighter bounds on the body in its comment. The three vertex loops' headers are now the original's
  `for (unsigned v = 0; v < geometry->numVertices; v++)` (from the line table's columns), with the same code.

## Learned

- A constant range of a flag starting at a compare before the branch, mid-block, comes from SimplifyCFG's
  `SpeculativelyExecuteBB` splicing a then-block that holds only the flag's `dbg.value` into its predecessor
  (`docs/symptoms/constant-range-starting-at-the-test-is-a-speculated-assignment.md`).
- `TriStripFollow`'s loop condition still has to read `nextIsLast`: with a plain `while (nextEdge)` it is 592
  bytes in the new shape too, and so is `nextIsLast = FALSE` in place of `= otherIsLast`. `while (nextEdge &&
  !nextIsLast)` matches as well. Dropping the early returns (letting `nextIsLast` end the loop) gives 656+ bytes and
  non-constant nextIsLast/otherIsLast locations, so the returns are the original's. Reading `turnResult` in the loop
  condition instead (`(!nextIsLast || turnResult) && nextEdge`) is 592 bytes in the new shape and adds a const-1
  range at the loop head.
- #1068's line-0 rows: in ours the `cmn`/`bne` of the nextIsLast test carry `if (nextIsLast)`'s location
  because the IR branch (one copy in each `currentAttempt` arm, tail-merged later) has the same location in
  both copies; the original's has none or differing ones. The `turnResult` test is folded with the
  `stripLen & 1` test by FoldBranchToCommonDest (`and` of both, split again by SelectionDAG) and keeps
  `if (turnResult)`'s location; the original's is line 0. Not explained yet.
- `_rpGeometryNativeRead`: the swap loop spans the original's lines 438 to at most 452 (the nightBoost `if` is 453),
  so its body is at most a dozen lines (ours has 20). `RwMemLittleEndian32`/`16` exist out of line in the original
  (0x1e1fb8, 0x1e208a), so a call to them would remain; the game's `SwapEndianness<T>` copies are 2-byte `bx lr`
  bodies, which wouldn't keep the loop alive until GVN.

## Next

- #1068: find what drops the location of the nextIsLast and turnResult branches (`-print-after-all` on the
  function, watching the branches' `!dbg`); `tools/cc-debug.sh -mllvm -debug-only=simplifycfg,jump-threading`.
- #798: only another build of `native.cpp` (or the maintainer accepting the reconstruction) can close it.
