# 2026-11-06: FAKEMATCH leads: LoadAnimFile's key-frame accessor (#1085), RxLockedPipeUnlock's hidden alloca (#1298)

**Done**

- `CAnimManager::LoadAnimFile` (#1085, closed): the four cases read their key frames through
  `&pAnimSeq->GetKeyFrame(0)` / `&pAnimSeq->GetCompressedKeyFrame(0)` instead of `pAnimSeq->m_pKeyFrames`, and the
  FAKEMATCH `bFirstNode = false;` in case 4 is gone. Bytes identical on armv7 and arm64, no DWARF difference
  (`dwcmp --loclists --scopes --inlined --types --frame` shows only the two older `node`/`key` hints).
- `RxLockedPipeUnlock` (#1298, not closed): unlockEndBlockSize's `= 0` is gone; a code-less block at the function's
  start (`if (pipeline != NULL) { RwUInt32 n; for (n = 0; n < pipeline->numNodes; n++) { } }`) gives the same bytes
  with the original's DWARF exactly (the constant 0 range is gone). Still a FAKEMATCH: the loop stands in for
  unknown compiled-out code.

**Learned**

- #1085: the 16 unexplained line-0 rows were two things. The `m_pKeyFrames` loads (8 rows) are the inline
  accessor: `GetKeyFrame` reads `m_pKeyFrames` in both arms of its has-translation test, the first SimplifyCFG (in the
  accessor's own body, before inlining) hoists the two loads with a merged location, which is empty, and the test
  folds away, so the inline leaves no DWARF. The columns agree: the size's `iNumKeys` is at 1187:55 (three characters
  after a plain `pAnimSeq->m_pKeyFrames`) and at 1205:65 and 1214:65 in the compressed cases (ten more:
  `Compressed`). The accessor's folded-away `flag` and `i` `dbg.value`s are the constant DBG_VALUEs between the
  `tCMPi8` and the `t2Bcc` of the first-node case 4 that the earlier trace asked for, so no `cbnz`
  (`docs/symptoms/line-0-field-load-is-an-inline-accessor-with-two-equal-arms.md`).
- The other 8 rows, the `iNumKeys` load in each `if (bBlockAllocInfo)` block, are still unexplained: the original's
  load has no location and no `dbg.value`. A load created after LowerDbgDeclare (the first InstCombine) without a
  location fits both, e.g. GVN's load PRE (`GVN.cpp`: "We do not propagate the old load's debug location") or
  InstCombine's `FoldPHIArgLoadIntoPHI` (no `setDebugLoc`); so does a load hoisted by the first SimplifyCFG with a
  merged location and sunk back later (its `dbg.value` would stay in the case block). No source shape for either yet:
  each needs another `iNumKeys` load (in a join, or at the start of the `if`'s other successor) that the line table
  doesn't show.
- #1298: `tools/m2rorder.py --search 16,13,12,11` on the form without the initialiser lists flips of single-store
  locals, deletions of the later loops' `nodeDef`/`node` (the DWARF has them) and "add 1 other before" any alloca up to
  totalOutputs. A local in a lexical block that ends with no code leaves no DWARF at all (LLVM only emits scopes that
  have instructions), so an empty loop's counter declared before the locals does it: four placements (top of the
  numNodes block, before it, before the parameter test with or without a NULL guard, a constant bound) all give the
  original's bytes and DWARF, on armv7 and arm64. The original's line table has 65 code-less lines between the
  opening brace (1638) and the parameter test (1704), room for such compiled-out checks
  (`docs/symptoms/code-less-block-local-adds-an-alloca-without-dwarf.md`).

**Decided**

- #1298 keeps a FAKEMATCH: the binary can't tell which code-less local the original had. The maintainer may close it
  as undecidable from the binary; it's left open with a `Released.` comment.

**Next**

- LoadAnimFile: the `if (bBlockAllocInfo)` blocks' `iNumKeys` loads (above). The original's line table puts the
  `if` bodies in braces with a blank line before each `if` (1188, 1190-1192), which ours doesn't mirror; no code
  difference.
