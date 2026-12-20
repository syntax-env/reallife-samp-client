# 2026-11-01: bameshop's TriStripMeshGenerate reaches the original's code (#29)

## Done

- `wip/RWMBR/SDK/world/bameshop.cpp` (chunk #29): 24 of 31 matching (was 21). `TriStripMeshGenerate` is 3184
  bytes (was 3200) and the original's code but for its calls to the static functions placed after
  `BuildMeshGenerateExhaustiveTriStrip`, which is still 12 bytes long (2680 against 2668); the Preprocess,
  DefaultIgnoreWinding and PreprocessIgnoreWinding wrappers match now that `TriStripMeshGenerate` has its size.
- `docs/symptoms/null-dbg-value-resolved-at-a-later-null-store.md` (new);
  `loop-at-function-depth-is-a-goto.md` extended to a loop inside a block.

## Learned

- The attempts loop of `TriStripStripTris` (inlined into `TriStripMeshGenerate`) is a goto loop: its body's
  `for (j ...)` and `switch (currentAttempt++)` sit at the else block's depth (columns 13, RenderWare's 4-space
  indents). With the label and two `goto nextAttempt;` the function is 3184 bytes; what remained was two spill
  slots swapped (i and tempTriPtr) and one add's operand order.
- The slots: `RwFree(triList); triList = NULL;` (the line gap after the free) takes triList off mem2reg's quick
  path, so the material loop's phis come out tempTriPtr before i, tempTriPtr's live range starts first, the greedy
  allocator spills it first and it gets the lower slot. `tools/m2rorder.py --search` listed it among the alloca
  changes that give the order. The `x = NULL;` after the three final frees (line gaps 2139/2142/2145) matter the
  same way: dropping them swaps the slots back.
- The original's only location for `outMeshInfo` is r10 at `outMeshes[i] = NULL` in the last loop: a `dbg.value`
  of a null pointer can't be lowered until that typed null constant gets a node, stays dangling across blocks and is
  emitted at the next use. `RpMesh *outMeshInfo = NULL;` gives exactly that range.
- Other DWARF evidence applied to both mesh generators: numOutMeshes/numAllocatedOutMeshes initialised at their
  declarations and `triPointerIndex = 0;` before the material loop (the listing order), the last loop's memcpy size
  in `meshSize` (its r2 range, no second indexSize), `buildStrip->stripLen + revBuildStrip->stripLen - 2` and
  `sizeof(RwUInt32) * buildStrip->stripLen` (columns), `**tempTriPtr++`, `while (NULL != stripList.head)`.
  `TriStripMarkTriUsed`'s `i` is an `RwUInt8` declared before newTri (still matches).
- `BuildMeshGenerateExhaustiveTriStrip`'s 12 bytes: the original keeps numTris in sl and spills bestLength, bestTri
  and offset around the search loop's compare; ours gives sl to bestLength (regalloc trace: offset, weight 0.98,
  evicts numTris, 0.58, from r10). Unchanged by: the six orders of the best-update, `bestLength < length`,
  four ways of writing `length`, `startTrisUsed = trisUsed;`, `while (NULL != entry)`, NULL stores after the strip
  frees (all 2680 bytes).

## Next

- `BuildMeshGenerateExhaustiveTriStrip`: the columns around `length` (TriStripFollow's call at 1581:33, `+ 1` at
  1590:43, the subtraction at 1590:60, `stripLen` at 1591:46) say it spans more lines than ours; the 9 blank-in-ours
  lines between `if (EDGEAVAIL(...))` (1532) and `for (k ...)` (1545) are unread. A phi-order search
  (`tools/m2rorder.py`) against the original's register assignment in the search loop is the next tool to try.
  Once it has its size, `TriStripMeshGenerate` and ExhaustiveIgnoreWinding match and the unit can move to `src/`
  (`RpBuildMeshGenerateTrivialTriStrip`, same size, to `config/nonmatching.csv`).
- `TriStripMeshGenerate`'s cacheOffset has a location in ours and none in the original.
