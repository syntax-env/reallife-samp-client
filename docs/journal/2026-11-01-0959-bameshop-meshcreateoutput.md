# 2026-11-01: bameshop's _rpTriStripMeshCreateOutput rebuilt to the original's size (#29)

## Done

- `wip/RWMBR/SDK/world/bameshop.cpp` (chunk #29): 19 of 31 matching (was 18): `_rpTriListMeshGenerate` matches now
  that the functions before its callee have their sizes.
- `_rpTriStripMeshCreateOutput`: rebuilt block by block from the line table (1690 bytes, idiff 0.38 -> 1834 bytes,
  every instruction the original's; only its `bl` to `_rpTriStripGetStrip` differs, because `TriStripFollow` sits
  between them and is 6 bytes short). What the binary and the columns showed:
  - The "tail blocks before the loop head" are no gotos: they're the joining loops' last statements, placed there by
    block placement. Every pass is a plain `for` over the end list.
  - The first pass flips the winding and joins (`*indices = indices[-1]; indices++;` then `*indices++ = index1;`:
    the columns show both styles, store at `=` with the `++` statement after the `;`) inside its found branch.
  - `curr = end = rwLinkListGetTerminator(...)` (column 18), `else if (NULL == polygon2 || ...)` and
    `else if (NULL == polygon3 || ...)` (the `||` at column 39), `if (curr == end && winding)` and
    `if (winding && curr == end)` (the second operand's branch takes the condition's column, the first the
    operator's).
  - Logic slips fixed (matter for the PC port): the index1 == indices[-2] / index2 == indices[-1] search emits
    index1 / index2 (the draft swapped them); the third case's StripIndex takes (indices[-3], index, testIndex) and
    sets the strip flag on `index` (the draft passed index first); the second case's winding fix-up writes
    indices[1], [2], [0], [-2] then `indices += 3` and flips the winding only on that path; the last pass flips the
    winding before emitting the index twice.
  - `_rpTriStripPolygonStripIndex` starts with `*index = index1;` (symptom
    `out-parameter-phi-starts-from-an-argument.md`): this took the rebuilt draft from 1936 bytes (idiff 0.24) to the
    original's 1834. Both helpers' compares are `index1 == polygon->vertIndex[i]` (columns), and
    `_rpTriStripPolygonWindingCorrect` ends in an `if` on index2 (its condition at column 9) returning
    `winding == 1` / `winding == 2`.
- `TriStripMeshGenerate`: trisUsed, trisUsedTemp, nextEdge, firstEdge and bestSize initialised at their
  declarations in `TriStripStripTris`: the DWARF's nextEdge starts as the zero register at the inlined body's start
  and its listing order is what these initialisers give. 3240 -> 3200 bytes (the original 3184), idiff 0.82 -> 0.72:
  every stack offset moved (the original's frame is still 8 bytes larger).
- `BuildMeshGenerateExhaustiveTriStrip`: `TriStripStripTrisExhaustive` initialises trisUsed, nextEdge, firstEdge,
  offset and bestLength at their declarations (bestLength's first DWARF range is const 0): our DWARF's listing order
  is now the original's exactly; the code doesn't change (2680 bytes, idiff 0.71).

## Learned

- `TriStripFollow`'s last 6 bytes are RegisterCoalescer's block order (symptom
  `latch-copy-left-by-the-coalescer-block-order.md`): `-mllvm -join-splitedges` gives 596 bytes, idiff 0.99. The
  coalescer takes the more connected block first, so the latch (3 edges) is joined with the header before the
  copy-only not-last block (2 edges); the original did the opposite. No source shape found yet.
- The debug compiler's `-print-before=` doesn't know `simple-register-coalescing` here; `-print-after-all` with
  `-filter-print-funcs` and `-debug-only=regalloc` does the job (the coalescer prints each block's name as it
  reaches it).

## Next

- `TriStripFollow`: find what makes the original's not-last block come before the latch in the coalescer's order
  (edge counts or block numbers); once it has its size, `_rpTriStripMeshCreateOutput` matches too.
- `TriStripMeshGenerate`/`BuildMeshGenerateExhaustiveTriStrip`: the frame (8 bytes larger in the original) and one
  more hoisted GOT value in the material loop. Both inlined helpers still lack buildStrip's DWARF location (the
  original has it, sharing a stack slot with newStrip).
