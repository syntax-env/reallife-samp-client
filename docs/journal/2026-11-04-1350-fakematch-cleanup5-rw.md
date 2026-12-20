# FAKEMATCH cleanup, final round: RenderWare and OS wrapper

Batch: #1081 (xboxtex), #1298 (p2define), #1304 (baresour), #1266 (LIBStringUtils). arm64 oracle and the IR first.

## Done

- #1081 solved: DecodeDXTColorBlock's alpha stores are a top-level `if (doColorCompare)` after the colour arms, with
  `doColorCompare = false;` at the end of the 4-colour arm and the 3-colour arm's colorTable[3] as a copy of
  colorTable[2]. Matches armv7 and arm64; `dwcmp.py --loclists --scopes --types --frame` is clean on both (the
  parameter's `=0` range now starts where the original's does, +0x224), the alpha stores are at the else's depth, the
  3-colour strd has the colorTable[2] row and the 4-colour colorTable[3] store line 0, as in the original.
- #1266 solved: OS_ConvertUTF16toUTF8's 2-byte lead is the column form `0xC0 | ((utf16[src] & 0x1F << 6) >> 6)`, with
  the 1-byte case as `utf16[src] % 256`; matches both builds, same rows as the original, no new DWARF differences.
- #1298 narrowed: CalcUnlockPersistentMemSize's sums are four statements (the two per-cluster sizes, then
  `numNodes * numClusters * sizeof(RxPipelineCluster *)` and `numNodes * (numClusters + 1) * sizeof(RwUInt32)`), which
  gives the original's rows (434:15 armv7; 437:48/437:15, 442:36/442:15 arm64) and its arm64 arithmetic. arm64 is 1760
  against 1756 now, and identical with and without the `= 0` FAKEMATCH, so arm64 can't judge it.
- #1304: no new handle (see Learned).

## Learned

- #1081: a parameter's location list ending in a constant range the draft lacks can be an assignment to it; here it
  turned an always-true guard into a test jump threading removes (`docs/symptoms/parameter-cleared-in-one-arm-threads-a-later-test.md`).
  A `colorTable[2] = colorTable[3] = ...` chain gets both stores sunk into the join (line 0 on both arms' copies).
- #1266: instcombine's narrowing of `and (zext x)` depends on the zext's other users when it gets there; a 1-byte case
  on the promoted value is such a user (`docs/symptoms/promoted-byte-keeps-a-zext-user-for-instcombine.md`). arm64 had
  also shown the 3-byte lead without its `(char)` matching, but arm64's row for that lsr (20:31, the cast operand's
  parenthesis) shows the cast.
- #1298: the remaining arm64 difference is the CSE of `numNodes * numUniqueClusters`: the original's shared mul has the
  caller's row (1767:34), so the caller's product dominated the inlined callee's at EarlyCSE time. Ours computes it
  twice (the callee's loop and `if` bump EarlyCSE's generation before the caller's reload of numNodes, and Reassociate
  then rewrites the caller's term as `(nc * 88) * nn`). Moving the term before the call (`nn * nc * 88 + Calc...`)
  shares the mul but adds it before the persistent size (armv7 1364).
- #1304: EarlyCSE's second run follows the module-level SimplifyCFG, so the multi-predecessor block it needs must
  survive SimplifyCFG (a cleanup dispatch or a phi-of-constants branch that only JumpThreading removes), which rules
  out unreachable-block forms. arm64's test computes the base as `ldrsw` + 64-bit add, the same sign-extended pointer
  arithmetic as the free-list code, so the test's macro isn't an integer form.

## Next

- #1298: a caller shape where `numNodes * numUniqueClusters` is computed before the inlined call but its `* 88` term is
  added last (line 1767's column 34 is the start of the `+=`'s right-hand side).
- #1304: a construct between lines 368 and 420 that leaves a SimplifyCFG-proof join and no DWARF local.
