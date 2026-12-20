# 2026-11-01: bameshop's TriStripJoin, RpTriStripDefaultCost and RpTriStripMeshTunnel match (#29)

## Done

- `wip/RWMBR/SDK/world/bameshop.cpp` (chunk #29): 15 matching (was 12), all from the line table's columns:
  - `TriStripJoin`: the second and third join cases are if/else statements whose branches both start with the same
    stores (hoisted above the test, line 0), with `(newStrip->stripLen & 1) && maintainWinding` in column order and
    `stripPtr == tempStrip` (symptom `common-stores-hoisted-above-the-test.md`).
  - `RpTriStripDefaultCost`: the inlined `_rpTriStripPolygonSharedVertex4` tests `l < poly3->numEdges` in the
    original, RenderWare's bug, kept (symptom `nested-search-tests-the-previous-loops-bound.md`).
  - `RpTriStripMeshTunnel`: `_rpTriStripTunnelValid` is `if (odd && !next) return FALSE;`, edges flipped,
    `result = CheckStrips`, then `if (!result || tunnel->length < 2) { flip back } else { RwUInt32 oldCost, newCost;
    ... result = oldCost > newCost; }` (the DWARF's block with oldCost/newCost on 2562; the cost block is laid out
    first in the code, lines 2564-2568); `_rpTriStripTunnelFind` assigns `polygon = tunnel->polygons[0] ==
    edge->poly1 ? ...` and re-reads `tunnel->polygons[0]` in the loop condition, tests `strip == edge->strip`, pushes
    `top->length` before `top->edge`; `_rpTriStripTunnelCheckStrips` has `temp` at function scope and `polygon !=
    next`; `_rpTriStripTunnelCost` declares `i` before `cost` (DWARF lines 2499/2500), which fixed the last swap.
- `RpBuildMeshGenerateTriStrip`: same code but for its local call's offset (it matches once `_rpTriStripMeshCreate`
  has its size): its three loops start at 1 and compare `[i-1]` with `[i]` (symptom
  `pairwise-loop-split-into-nested-loops.md`), and `indices +=` comes before the header total.
- `TriStripFollow` (600 against 596 -> 590, idiff 0.41 -> 0.93): written as the line table has it (the
  `currentAttempt <= 3` if/else picking bestTri, `if (!bestTri) break;`, `addedTris++` on 906, one macro per edge
  for the free-triangle sum, turnResult FALSE/TRUE where the DWARF has them, two copies of the `v3` store tail);
  `TriStripGetTriEdge` is three ifs (no `i` in its DWARF; rows 607/613/619). The DWARF's locals now match.
- `_rpTriStripMeshCreate` (632 against 640, idiff 0.91 -> 0.95): `poly++` is inside the degenerate test's `if`
  (its `adds r3, #0x34` has 3037:13, one level deeper than the loop body, and the degenerate branch jumps past it),
  so degenerate triangles reuse the slot; that was a logic slip, and it fixed the spill differences. Left: testEdge
  in r6 where the original has r8 (the 8 bytes are its wide encodings).
- `RpTriStripMeshQuick` (1148 against 1172 -> 1182, idiff 0.26 -> 0.98): rewritten from the columns (the adjList
  search loop with the processing inside `if (curr != end)`, `test != NULL && rwLLLinkAttached(...)` tests,
  `if (next) {...} else { test = NULL; }` in both strip walks, `0 != test->testFrame`).

## Learned

- The register coalescer joins copies block by block in order of loop depth, then of pred+succ count
  (`compareMBBPriority`, RegisterCoalescer.cpp:3045; `join-splitedges` is off): `TriStripFollow`'s latch (3 edges)
  goes before the not-last path's copy block (2), so the latch phi joins the header's register; the original
  keeps it in r0 with the copy in the latch. Phi order doesn't change it (IR surgery, 144 orders).
- Columns read well for RenderWare's 4-space indentation: a `?:` condition's compare takes the condition's first
  column, a subscript load the base's first column, a member load the member name's; macros (`rwLLLinkGetData`,
  `rwLinkListGetFirstLLLink`, `rwLLLinkAttached`) take one column. A loop's test takes the keyword's column.

## Next

- `RpTriStripMeshQuick`: the j loop's two tests stay separate branches in the original (`length = 1` between them).
- `_rpTriStripMeshCreate` (8 bytes short): testEdge's register; then `RpBuildMeshGenerateTriStrip` matches too.
- `_rpTriStripMeshCreateOutput`, `TriStripMeshGenerate`, `BuildMeshGenerateExhaustiveTriStrip`: read their columns
  the same way (the drafts are from the code).
