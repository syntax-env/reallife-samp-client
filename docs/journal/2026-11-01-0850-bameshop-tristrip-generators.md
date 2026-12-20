# 2026-11-01: bameshop's TriStripMeshGenerate and the exhaustive generator rebuilt from the columns (#29)

## Done

- `wip/RWMBR/SDK/world/bameshop.cpp` (chunk #29, stacked on #1051): still 18 of 31 matching, but the two
  generators are rebuilt block by block from the binary and their line tables' columns, every DWARF local present
  (`tools/dwcmp.py`: OK for both, with the inlined `TriStripStripTris`/`TriStripStripTrisExhaustive`):
  - `TriStripMeshGenerate`: idiff 0.45 -> 0.82 (3228 -> 3240 bytes, the original 3184).
  - `BuildMeshGenerateExhaustiveTriStrip`: idiff 0.44 -> 0.71 (2560 -> 2680 bytes, the original 2668).
- What the binary and the columns showed (logic slips fixed for the PC port too):
  - Output meshes are built through `meshEl` with `bytes` (no `outMesh` local); `numMats` is reset to 1 and reused
    as the index while splitting `outMeshInfo` by material (columns of `outMeshInfo[numMats]`), stores in
    material/numIndices/indices order; `stripList.head = NULL` once before the material loop; `indexSize` in the
    header loops; `firstMeshOffset` before `totalIndicesInMesh`.
  - `TriStripStripTris`: the one-triangle strip is `newStrip` (its DWARF range), the two working strips are
    `buildStrip`/`revBuildStrip`, the start edge sets `bestOffset`; attempts are `switch (currentAttempt++)`
    (the `++` at column 35 on 1237) over `cacheOffset`/`bestOffset`, then `switch (offset)` for the edges,
    `source = &triList[binListArray[i].head->tri]` and `vertIndex[(1 + offset) % 3]` (the `+` and `%` columns);
    `trisUsed += TriStripFollow(...)` (column of the call 12 after the statement's), `testResult` from the
    `currentAttempt <= 3` if/else; the last attempt's strip after `if (currentAttempt < 4) continue;`; memcpy sizes
    are `stripLen * sizeof(RwUInt32)` (the draft had RwUInt16; the original copies twice the bytes).
  - The draft let every attempt overwrite `trisUsed`; the binary restores it, done here through `trisUsedTemp`
    (whose DWARF `const 0` this reproduces: symptom `dwarf-const-local-can-hold-dropped-values.md`).
  - The exhaustive search: `for (j = 0; j < 3; j++)` with `edge[(1 + j) % 3]` and `switch (j)`, `offset = j` on a
    better length; `MarkTriUsed(entry, ..., 1)` is inlined (line 651) as in the original; the `[0]` path sets only
    `used`.
  - `preprocess` picks the first attempt with `if (preprocess) currentAttempt = 0; else currentAttempt = 3;` (the
    ternary ties the other constant).

## Learned

- Symptom `last-pass-after-continue-merges-the-loop-test.md`: `if (attempt < N) continue;` before the final pass
  (0.64 -> 0.82), where `if (attempt == N) {...}` keeps a second compare.
- RenderWare files here are indented with 4 spaces; `RwMalloc`'s call column is the continuation line's when the
  cast and the call are split (`x = (T *)` / `RwMalloc(...)`), and macro tokens share one column (EDGEAVAIL).

## Next

- Both generators: register allocation and spills (the original's frame is 8 bytes larger), the start-edge
  choice's block layout. Initialising nextEdge/firstEdge (the DWARF's first range for both is r10 = 0) looked
  right but lowered TriStripMeshGenerate to 0.72; retry once the rest is closer.
- `_rpTriStripMeshCreateOutput` (0.38): its first comment now lists what was read from the binary; the joining
  passes share their tails as blocks before the loop head, so expect gotos or a state flag.
- `TriStripFollow` (590/596), `RpBuildMeshGenerateTrivialTriStrip` (register swap): unchanged.
