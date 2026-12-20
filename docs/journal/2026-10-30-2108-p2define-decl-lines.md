# 2026-10-30: p2define PipelineCalcNumUniqueClusters from its declaration lines

**Done** (chunk #23):
- `wip/RWMBR/SDK/src/pipe/p2/p2define.cpp` 25/28 (was 24/28): `PipelineCalcNumUniqueClusters` matched with its
  locals declared on the lines the DWARF gives them (`newAddress, lastAddress` on 187, `numUniqueClusters` on 188,
  `i, j` on 189). The draft had them in the DWARF's listing order, which isn't the declaration order (§4.11).
- `CalcNodesOutputsCompactedMemSize` (inlined into `RxLockedPipeUnlock`): the DWARF lists `i, size` on line 397.
  A loop over the nodes that adds `nodes->numOutputs * sizeof(RwUInt32)` to `size = numNodes *
  sizeof(RxPipelineNode)` now gives the original's distributed product (`mul numNodes, numOutputs`; `lsls #2`;
  `add ..., numNodes * 40`). `RxLockedPipeUnlock` still differs (1380 bytes against 1368).
- `p2altmdl.cpp` and `p2dep.cpp` are unchanged except for notes in their first comments. One finding: a pointer
  started at `clusters[-1]` and incremented at the top of the loop matches `_rxPacketDestroy`. Nothing in the line
  table supports that shape, so the draft doesn't use it.

**Learned:**
- Before permuting declaration orders, read the abstract DIE's `DW_AT_decl_line`s (`llvm-dwarfdump
  --name=MANGLED --show-children`, the entry with `DW_AT_inline`). Here they fixed both the phi copies at the
  function's entry and the inner loop's registers. A permuter run found another order that also matched, but that
  order goes against the lines.
- A sum of a loop-invariant term over a loop is turned into a product by SCEV and keeps the term distributed. Where
  the original multiplies two terms separately and an unused-looking `i` is in the DWARF, look for a loop.

**Next:** `RxLockedPipeUnlock`'s registers from its start, `RxLockedPipeAddFragment`'s error tails,
`RxPipelineInsertDebugNode`; `p2dep.cpp`'s `_IoSpecSearch4Cluster` loop shape.
