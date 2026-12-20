# 2026-10-31: bameshop's vertex helpers have one exit (#29); RwStreamClose and p2resort leads (#24)

## Done

- `wip/RWMBR/SDK/world/bameshop.cpp` (chunk #29): 12 matching (was 11). `_rpTriStripGetStrip` matches: its body
  is an `if (!*polygon2) {...} else {...}` with no early return (the line table's columns put `*polygon3 = ...` on
  3079 at two levels of indentation), `*index3` is chosen by `if (!*polygon3)` (SharedVertex2 inlined at 3082,
  SharedVertex3 at 3087), and the four vertex helpers it inlines have a single exit (`goto found;` /
  `break`, symptom file `search-result-reloaded-at-one-return-is-a-goto.md`).
- Same bameshop draft, no code change, written as the line table has it: `RpTriStripDefaultCost`'s while loop at
  the function's top level (line 3987, after nested ifs that set next2/next3 with else branches), the trivial
  tri-strip loop as `while (--numStrips >= 0)` (the IV start has column 12, the `--`), `_rpTriStripMeshCreate`'s
  edge test as `index2 == testEdge->vert2 && NULL == testEdge->poly2 && 2 == _rpTriStripPolygonSharedVertices(...)`
  (each line's column 25 is an `&&` or the condition's start; `NULL ==` and `2 ==` fit the member columns 46 and 82).
- Chunk #24: nothing improved, no pull request (see below).

## Learned

- RenderWare's 4-space columns read well with the rules from #914/#916: `->member` loads take the member's
  column, `&&` chains that continue on the next line put the operator at the continuation's start.
- `RwStreamClose` (bastream.cpp, 148 against 152): the DWARF wants the local `result` (assigned only in the
  file-name case: its one location range is after `RwFclose`) and a block local `RwMemory *mepMem = pData` (line 784,
  its location is pData's register at the entry, because a local bound to an argument gets its DBG_VALUE there).
  Written that way the DWARF matches but the code doesn't move. The difference is in machine code sinking: ours
  sinks the `TRUE` for both of the memory case's exits into split edges that tail-merge with the custom case's; the
  original keeps one `movs r5, #1` at the memory case's entry (hoisted from its two successors) and if-converts the
  stores with a second `movne r5, #1`. Case order, `!= NULL`, nested ifs, an empty merge block (IR surgery) and
  `-machine-sink-split-probability-threshold` don't change it.
- `_rxSelectionSort` (p2resort.cpp): every form of the four early tests (one `||`, four ifs, nested positive ifs,
  `&&` around the body) compiles the same; the original's lines 305-307 have the tests at columns 26/26/23, which
  none of the obvious spellings give, so its condition is still unread.
- `RpBuildMeshGenerateTrivialTriStrip`'s register swap survives every phi order and every use-list order of the
  triangle pointer's phi and of numTriangles (IR surgery).

## Next

- `TriStripFollow`: the line table's structure (explicit `currentAttempt <= 3` if/else on lines 874, 940 and 979,
  `addedTris++` on 906) is in the draft's first comment; written so it is 614 bytes, the details still need work.
- `TriStripJoin`: its search loops are shaped differently (rows of 1891-1892 inside the first search).
- `RwStreamClose`: find a source shape for the memory case that keeps the `TRUE` in its entry block.
