# 2026-11-01: pathfind.cpp: Find2NodesForCarCreation and RecordNodesClosestToCoors match (chunk #90)

**Done:** `wip/Code/Control/pathfind.cpp` from 89/94 to 91/94 (funcdiff's count, clang.exe).

- `Find2NodesForCarCreation` (812 for 852): the original reloads `ThePaths` from the GOT in each of the three unrolled
  `These2NodesAreAdjacent` copies. The draft passed `aNodes[0]`, whose load LICM hoists (a local array is
  dereferenceable), so the GEPs were built once; `These2NodesAreAdjacent(*ClosestNode, aNodes[C])` (the pointer it
  just stored `aNodes[0]` to) keeps them per copy, and then jump threading also splits the second node's empty path
  as the original does. Symptom file `got-reload-per-unrolled-copy-is-a-load-through-a-pointer.md`.
- `RecordNodesClosestToCoors` (288 for 300): the second loop counts down, `Int32 N = NoOfNodes; while (N > 0)`, and
  stores to `ClosestNodes[NoOfNodes - N]` (the store's `=` at 4031:32 is 27 characters in, the `>` at 4020:11; the
  DWARF's N is `const 4` then `const 3` in Find2Nodes). LSR then builds the original's pointer IV and the
  `sub; cmp #1; bgt` counter. Symptom file `index-written-as-count-minus-countdown.md`. The empty branch could equally
  be `break;` or `N = 0;` (same code and DWARF).
- `FindNextNodeWandering` (still 968 for 972): reshaped from the columns, no code change: `if (!StartNode.IsEmpty())`
  at the top level (2394:6), `DiffX * DirX + DiffY * DirY` (2468: `*` 25, `+` 32, `*` 40), `CMaths::Abs(DiffY)*2.0f`,
  `(-DiffX)`, `-DiffX*2.0f`, `Max(7.0f, Width/8.0f)` (2405's `>` at 153, `/` at 190), and the last loop through
  `AdjNode` after `if (!IsRegionLoaded(OriginalNode)) return;` (2524 is at depth 2). Its DiffX..DotProd lines are at
  column 9 under an `if` at column 5: the original indents there with something other than one tab per level.

**Learned:** `AddDynamicLinkBetween2Nodes_For1Node`'s gap is LSR: the copy loop is processed first (sibling loops go
in reverse program order) and builds its destinations from the search loop's FreeBlock phi, which costs no register
while it exists (`isExistingPhi`), adding IVs to the search loop; the original's copy loop uses one IV
`{ToIndex,+,1}` whose start is the search IV's post-increment value minus 12 (the `subs r1, #0xc` carries the copy
loop's line). An LCSSA phi in IR surgery (ToIndex opaque to SCEV) gives 586 bytes, close but not it. Source variants
tried without effect: do/while, `for(;;)`, `GetRegion() != EMPTY`, `FreeBlock + C` in the copy, indexing from
`pNode->IndexAdjacentNodes`, separate Index increments, a FreeBlock offset from 0.
DoPathSearch's `dwcmp --frame`: the original spills `pTargetNode` (sp+0x1c) where ours spills `CurrentRoughDist`
(sp+0x24); swapping CurrentRoughDist/CurrentHashValue's declarations costs 4 bytes.

**Next:** AddDynamicLink's search loop phi (what makes `{NumAdj,+,12}` not an existing phi for the copy loop's
LSR), FindNextNodeWandering's and DoPathSearch's register allocation (`-debug-only=regalloc`).
