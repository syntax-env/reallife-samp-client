# FAKEMATCH cleanup by compiler trace: RenderWare

Batch: #1068 (bameshop), #484 (baim3d), #1298 (p2define), #1304 (baresour), #1062 (p2altmdl). The method was to pin
the pass and read the decision in `build/clang-r15c-src`. Stacked on #1734.

## Done

- **#1062 closed as the original's shape.** RXPACKETCLUSTERRESET's one-word flags/stride clear has to be a single i32
  store, or a memset of 4 bytes or fewer, in the frontend's IR. LSR picks the loop's base from the stores it sees, and
  nothing between the frontend and LSR merges two i16 stores:
  - InstCombine doesn't merge stores.
  - MemCpyOpt's `MemsetRange::isProfitableToUseMemset` declines a pair of stores.
  - With `data`'s store next to them, MemCpyOpt makes an 8-byte memset instead (checked with
    `-debug-only=memcpyopt`; armv7 188/192, arm64 `str xzr`).
  - DAGCombiner's `MergeConsecutiveStores` runs after LSR.

  The spelling (cast or `memset(_cl, 0, 4)`) can't be decided from either binary. The FAKEMATCH tag is gone and the
  evidence comment stays.
- **#1068 narrowed.** The trace found the mechanism (below). A form now matches armv7 (596) **and arm64** (804), with
  `dwcmp --loclists --scopes --inlined --types --frame` clean. The old form matched armv7 only, and arm64 was 812. The
  "is last" tests are `?:` conditions of their `if`s, and nextIsLast/otherIsLast are only set to FALSE (const 0 in
  the DWARF, mem2reg's quick path). The rest is the arm64 shape from round 3 (`nextEdge = NULL` paths,
  `while (nextEdge)`). It stays a FAKEMATCH: the columns (942:36/942:40 = `nextIsLast = !nextEdge ||
  !EDGEFREE2(nextEdge);` at depth 3) say the arms were assignments, and the original's tests have line-0 rows where
  ours carry the `?:`'s.
- **#484, #1298, #1304:** traces posted as `Released.` comments. No source change.

## Learned

- **#1068:** the copy's place is decided in `RegisterCoalescer::joinAllIntervals`. Blocks are sorted by
  `compareMBBPriority`: loop depth, then pred+succ count, then block number. The not-last block (1 pred + 1 succ)
  loses to the latch (2 + 1). The latch's copy joins the header phi first, so the not-last block keeps `mov r1, r0`.
  - With one test per arm, the not-last block has two predecessors. It ties the latch and wins on number, and the
    latch keeps the copy (the original).
  - The per-arm tests disappear in the first module-level SimplifyCFG (`SinkThenElseCodeToEnd`, `.sink` phis). It
    sinks only once `FoldCondBranchOnPHI` has threaded the `!nextEdge` constant edges, because two conditional
    predecessors block it.
  - `if (c ? A : B)` avoids the merge entirely (`EmitBranchOnBoolExpr`).
  - Early tail duplication can't add the predecessor: the `cmn; bne; b` test is 3 instructions, over the limit of 2.
  - (`docs/symptoms/coalescer-block-priority-leaves-copy-in-single-pred-block.md`.)
- **#484:** clang 5 emits the right-hand side first for every scalar `=` and `op=`
  (`EmitBinaryOperatorLValue`, `VisitBinAssign`, `EmitCompoundAssignLValue`). Only aggregate assignment, call
  arguments or binding the address to a local come address-first. The first (pre-SROA) SimplifyCFG's hoist stops at
  the parameter's alloca load.
- **#1304:** in the natural form, the free-list block has one predecessor in every dump up to EarlyCSE's second run.
  No pass deletes a join; the frontend never makes one. `EarlyCSE::processNode` bumps the generation only at
  multi-predecessor blocks.
- **#1298:** EarlyCSE keeps the earlier instruction's row. So the shared mul's caller row (1767:34) means the
  caller's `numNodes * numUniqueClusters` was evaluated before the inlined callee's mul. Reassociate's rank order
  explains why ours can't recover it after the generation bump.
- `tools/cc-debug.sh` has no arm64 mode. For arm64 IR experiments, the release `ndk-clang` discards value names, so
  edit numbered blocks (and add the new predecessor to the successor's phis).

## Next

- #1068: an assignment-form source whose arm compares aren't sunk. Candidates: each arm's value used twice (a later
  read of nextIsLast), or a merge block `BlockIsSimpleEnoughToThreadThrough` rejects. The old loop condition did that.
- #1298: the three-line `numNodes * numUniqueClusters * 88 + Calc(...)` with `-debug-only=reassociate` on the add
  tree.
- #1304: a second edge into line 420 from the code-less lines 375-395 or 409-419.
