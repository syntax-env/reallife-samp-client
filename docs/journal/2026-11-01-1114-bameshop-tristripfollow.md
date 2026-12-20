# 2026-11-01: bameshop's TriStripFollow and _rpTriStripMeshCreateOutput match (#29)

## Done

- `wip/RWMBR/SDK/world/bameshop.cpp` (chunk #29): 21 of 31 matching (was 19).
  - `TriStripFollow` (590 -> 596 bytes, matches) through a FAKEMATCH loop condition, `while (!nextIsLast &&
    nextEdge)` with `nextIsLast = FALSE;` on the turn path (cleanup issue #1068), plus the v3 search's compares
    written `vertIndex[k] != v1 && vertIndex[k] != v2` (v2 first swapped v1's and v2's registers, r9/r8; this part is
    plain source order, no FAKEMATCH).
  - `_rpTriStripMeshCreateOutput` matches now that `TriStripFollow`, between it and `_rpTriStripGetStrip`, has its
    size.
- `docs/symptoms/latch-copy-left-by-the-coalescer-block-order.md` extended with what changes the coalescer's order.

## Learned

- The register coalescer's block order (`compareMBBPriority`: loop depth, then pred+succ count, then block number)
  needed the not-last path's copy-only block to reach three CFG edges: a second predecessor ties it with the latch
  and its lower block number then wins. Two ways found: IR surgery splitting the nextIsLast compare (which
  SimplifyCFG sinks out of the two `currentAttempt <= 3` arms into one block, `SINK:` in `-debug-only=simplifycfg`)
  back into the arms, or a second test of the flag in the loop condition, which jump threading turns into a second
  edge into the copy block. Both give the original's 596 bytes; only v1/v2's registers were left.
- What the original's line table says against both: the compare-and-branch rows of `if (nextIsLast)` and
  `if (!otherIsLast)` are line 0 in the original (ours carry the ifs' lines), and turnResult's const-1 location starts
  before the otherIsLast compare (+0x206; ours +0x20a, the turn block). A branch with no location comes from a
  transform that creates it (JumpThreading's select unfolding, `BranchInst::Create` without a location) or from
  branch folding merging copies with different lines; a dbg.value moved ahead of a test comes from SimplifyCFG's
  SpeculativelyExecuteBB, which splices a whole then-block (dbg.values included) into the predecessor. Neither is
  pinned down yet.
- Tried without effect (590 each): ternary `? TRUE : FALSE` forms of the IsLast assignments, `if (!nextIsLast)` with
  swapped branches, `!= FALSE`, a `continue` on the not-last path, `break` or `nextEdge = NULL` instead of the
  in-loop returns, resetting the flags elsewhere, five other definitions of the EDGEFREE macros (same or mixed per
  arm). `-simplifycfg-sink-common=false` alone gives 602. Separate backedges (no shared latch, IR surgery) give
  642. Reading turnResult in the loop condition (`(!nextIsLast || turnResult) && nextEdge`) matches but gives
  turnResult a const-1 range at the loop head the original doesn't have; `nextEdge && ...` first puts the entry test
  at the `&&` column (the original's is the `while` keyword's, 854:5) and is 688 bytes.
- `TriStripMeshGenerate`: the 8 extra bytes of frame aren't a hoisted global (both hoist the same 17 loads of
  RwEngineInstance/meshModule out of the material loop): the original keeps the material's triangle count in r0 and
  spills it around `TriStripBinEntryArrayCreate` (`[sp, #0xa8]`), where ours keeps it in r8 and uses r6 for the
  shared zero (the original r10). A global register-allocation difference; not pursued further.

## Next

- #1068: find the control structure around the nextIsLast/otherIsLast tests that gives their line-0 rows.
- `TriStripMeshGenerate` (3200/3184) and `BuildMeshGenerateExhaustiveTriStrip` (2680/2668): the regalloc trace
  (`-debug-only=regalloc`) for the triangle count's live range against the original's spill; the b.w wrappers
  follow their sizes. `RpBuildMeshGenerateTrivialTriStrip`: register swap, unchanged.
