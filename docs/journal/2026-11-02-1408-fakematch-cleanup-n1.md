# 2026-11-02: FAKEMATCH cleanup, follow-up batch N1 (RenderWare)

**Done**

- #1298 (`RxLockedPipeUnlock`): the size computation is now written as the DWARF's location lists have it
  (topSortBlockSize = maxNodes * 180; depChaseBlockSize = maxNodes * 12, then += the compacted size,
  += numNodes * sizeof(rxReq), += the persistent size and the per-cluster requirements; unlockStartBlockSize =
  topSortBlockSize, raised to depChaseBlockSize). Its remaining FAKEMATCH is `unlockEndBlockSize = 0` at the
  declaration: one constant-0 location range the original lacks, instead of three location lists that disagreed.
  Not closed.
- #484, #1081, #1304: not solved; the FAKEMATCH comments of #484 and #1081 say what was learned, and each issue has a
  `Released.` comment.
- `make` identical.

**Learned**

- #1298: the i/offset register swap in the outputs-compaction loop is mem2reg's phi order (`tools/cc-debug.sh
  -debug-only=regalloc` shows only the two preheader constants' live ranges starting at other slots; the IR after
  CodeGenPrepare differs only in the loop header's phi order). With unlockEndBlockSize assigned once it takes the quick
  path, totalOutputs moves into its slot of the alloca list, and the header's phis come out as totalOutputs, i,
  outputs, newOutputs instead of i, outputs, newOutputs, totalOutputs. `tools/m2rorder.py --search` lists only flips
  of single-store locals, deletions of the later loops' `nodeDef`/`node` locals and an extra alloca before
  `totalOutputs`; none of them leaves the DWARF as it is
  (`docs/symptoms/zero-initialiser-off-quick-path-leaves-a-location.md`). The right-hand side of line 1767 can't
  decide it (it changes no alloca), so the issue's macro idea doesn't apply.
- #1298, separately: the inlined `CalcUnlockPersistentMemSize` has the locals `blockSize` and `node` in the original
  and no `i`. A pointer loop (`for (node = pipeline->nodes; node != &pipeline->nodes[numNodes]; node++)`) keeps the
  caller's size (1368 bytes) but changes its registers throughout; `<` costs 8 bytes.
- #484: the line table fits RenderWare's if/else with a store in each arm (the store and the address have no row:
  `getMergedLocation` gives nothing to copies of different lines). At -O0 the `pipeline` arm starts with the load of
  its parameter (clang evaluates the right-hand side first), so the first SimplifyCFG can't hoist the common address
  and sinks address and store into the join instead (76 bytes). `pipeline = X = P;` in the other arm keeps the stores
  apart (that arm's last store is to `pipeline`), and the later SimplifyCFG hoists the address, but by then
  InstCombine has made that arm's copy an `i32` store (the load's only user is a store), so the stores never merge:
  64 bytes with the return's loads after the store, like the return-in-each-arm forms.
- #484: in clang 5 an `if` condition's compare takes the condition's start column (`if (pipeline == NULL)` puts the
  `cmp` at the `p`), so a compare at the start of the condition doesn't tell `p == NULL` from `p`.
- #1081: a second top-level `if (doColorCompare && colorTable[0] <= colorTable[1])` reproduces 892 bytes. After GVN the
  second compare is an `icmp` identical to the first, but in a block the first one doesn't dominate, so GVN doesn't
  merge them, and LazyValueInfo, which only relates values to constants, can't thread the 4-colour arm's copy.
- #1081: the original's columns put the OR section's index in double parentheses
  (`colorTable[((dxtBlock[4] & 0xC0) >> 6)]`: the load at 28, the `&` at 40, the `>>` at 48 on line 145), and the
  `pixels[pitch ...]` subscripts of both sections are one character longer than ours. Cosmetic, not changed.
- #1304: the original's line table has no rows for lines 377-395 (between the `if (!entry)` block and the list
  insertion) and 409-419; the arena test's condition spans lines 368-369. The second RWERROR's `_rwErrorCode` scope is
  missing from the DWARF, consistent with both error tails being sunk into one block.

**Next**

- #1298: an extra non-quick alloca before `totalOutputs` that leaves no DWARF trace (a compiler temporary created
  before line 1716?), or a pair of changes; `tools/m2rorder.py` only searches single changes.
- #484: a natural form whose `platformIm3DTransformPipeline` load has a non-store user at the first InstCombine.
