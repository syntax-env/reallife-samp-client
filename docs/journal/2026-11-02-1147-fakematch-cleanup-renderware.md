# 2026-11-02: FAKEMATCH cleanup, RenderWare batch

## Done

- `_rxSelectionSort` (p2resort.cpp, #1023): the inner loop counts down, `for (n = numElements - 1; n > 0; n--)`.
  Every location list now matches (`n` and `numElements` differed before), the code is unchanged and the FAKEMATCH
  is gone. `docs/decompiling.md` §4.5's row for this shape is corrected.
- Released with notes, no code change: #1062 (p2altmdl cluster reset), #1081 (xboxtex alpha guard), #1298
  (p2define block sizes), #1304 (baresour arena scope). #798 and #1068 weren't attempted.

## Learned

- The original's DWARF said it: `n`'s location list starts in `r0` (the register `subs r0, r1, #1` fills with
  `numElements - 1`), then its spill slot. An up-counting `n = 0` loop gives `const=0`. `n > 0`, `n != 0` and `0 < n`
  give the same code and put the operator at column 41, where the line table has it. `n` keeps that location
  because LSR rewrote the loop's IV, so nothing else describes it.
- Why `n < numElements - 1` can't match: IndVarSimplify runs its `SCEVExpander` with canonical mode off
  (`Rewriter.disableCanonicalMode()`). `FindValueInExprValueMap` only reuses an existing value for an expression
  containing an addrec in canonical mode. So LFTR's limit, `{numElements - 1,+,-1}` over the outer loop, is expanded
  literally as a second outer phi, never as the existing `numElements - 1`.
- One row is still unexplained either way: the original's LSR increments are at 320:20 (the init's `=`) and its
  hoisted `subs`/`mla` at 320:41. Ours puts the increments at the compare's column (41) and the `subs` on line 0.
- p2altmdl (#1062): `_rxPacketDestroy` matches with separate `flags = 0; stride = 0;` stores. Only
  `_rxEmbeddedPacketBetweenNodes` needs the one-word clear. A macro indexed by packet and slot
  (`(_p)->clusters[_i].field`) still bases the loop at `flags` (188 bytes against 192).
- xboxtex (#1081): moving the alpha stores out to a second top-level `if (doColorCompare && colorTable[0] <=
  colorTable[1])` after the if/else would put them at the depth the columns give. It isn't threaded into the
  3-colour arm (colorTable lives in memory), so the function is 892 bytes against 874.
- p2define (#1298): the DWARF-consistent block sizes keep the i/offset register swap in the compaction loop. That
  includes the max written as a ternary or as `<`, and the per-cluster term grouped onto line 1767 or after the
  persistent size. Line 1767's column 34 holds both `numNodes * 20` and `numNodes * numUniqueClusters`: it's the
  first column after `depChaseBlockSize += `, so the right-hand side was probably one macro (a macro's tokens share a
  column).
- baresour (#1304): the mechanism is EarlyCSE's `if (!BB->getSinglePredecessor()) ++CurrentGeneration;`
  (EarlyCSE.cpp:581). Any block with more than one predecessor between the arena test and the free-list code stops
  the reuse at both EarlyCSE runs.

## Next

- #1304: look for source that puts a block with more than one predecessor (not a scope with a local) before line
  420, and that survives the first SimplifyCFG.
- #1298: try a macro for line 1767's right-hand side.
