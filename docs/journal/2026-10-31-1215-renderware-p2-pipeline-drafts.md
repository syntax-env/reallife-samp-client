# 2026-10-31: RenderWare p2 pipeline drafts (#23): _rxPacketDestroy, AddFragment, InsertDebugNode

**Done:** `wip/RWMBR/SDK/src/pipe/p2/p2altmdl.cpp` 1 to 2 of 3 functions, `p2define.cpp` 25 to 27 of 28 (counted
with clang.exe). `p2dep.cpp` untouched.

**Learned:**
- `_rxPacketDestroy`: the clusters[-1] start with the increment at the top of the body (found 2026-10-30 and left
  out for lack of evidence) has evidence after all: `cl` has no location in the original's DWARF (out of line and
  inlined), ours keeps one with a pointer started at clusters[0]; the pointer's set-up and increment have no rows of
  their own (LSR made them). The clearing is a macro (one row for the whole body), and `pipeline` is assigned apart
  from its declaration (254:24) (`pointer-local-without-location-is-not-the-iv.md`).
- `RxLockedPipeAddFragment`: the error blocks (2529, 2533) sit in an `else` after the body, and the clean-up loop is
  `while (n--)` (2511, columns 24/25) inside an `else` of `if (n == fragLength)`.
- `RxPipelineInsertDebugNode`: the `before == NULL` and `after == NULL` cases come first (3032/3034, 3052/3054);
  `PipelineNode2Index` returns early (`return (RwUInt32)-1;`); the cluster search sets `j = numClustersToRequest + 1`
  (the original's `addeq` before `j++`) (`found-value-plus-one-before-the-loop-increment.md`).
- `RxLockedPipeUnlock`: the failures after the second ReallocAndFixupSuperBlock and the termination loop reach
  LockPipelineExpandData at the end of the function (inlined at line 2009, after the parameter errors at 1995/1999):
  a `goto failed`. The draft follows that now; it is 4 bytes longer than the nested shape (1384 against 1368) and the
  numNodes/nodes registers are still swapped from the start (`cleanup-call-after-the-error-blocks-is-a-goto.md`).

**Next:** `_rxEmbeddedPacketBetweenNodes` (LSR base at numAlloced; tried index forms listed in the draft),
RxLockedPipeUnlock's registers, then p2dep.
