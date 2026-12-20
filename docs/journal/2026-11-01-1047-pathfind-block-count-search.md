# 2026-11-01: pathfind.cpp: AddDynamicLinkBetween2Nodes_For1Node matches (chunk #90)

**Done:** `wip/Code/Control/pathfind.cpp` from 91/94 to 92/94 (funcdiff's count, clang.exe).

- `AddDynamicLinkBetween2Nodes_For1Node` (614 for 590): the search for a free block counts blocks,
  `while (!pAdjacentNodes[Region][NumAdjNodesOnList[Region] + FreeBlock * 12].IsEmpty()) FreeBlock++;` with
  `ToIndex = NumAdjNodesOnList[Region] + FreeBlock * 12;`. The evidence: the original's `FreeBlock` has no DWARF
  location at all (LSR deleted its phi; ours, stepping by 12, kept it), the search loop's only add carries the
  `while`'s line and column (an LSR-made IV), and the copy loop starts from that IV minus 12. LSR's trace
  (`-debug-only=loop-reduce`) showed why: the copy loop is reduced first and rates `{Base,+,12}<search loop>` as a free
  register while the search loop has a phi with exactly that SCEV (`isExistingPhi`), so ours built the copy's
  addresses from it and added byte-offset IVs to the search loop. Counting blocks makes the phi `{0,+,1}`. Its DWARF
  locations now match the original's exactly. Symptom file `search-index-written-as-block-count-times-stride.md`.

**Learned (FindNextNodeWandering, still 968 for 972):** in the original `StartNode` stays one i32 (r11) from the
`FindNodeClosestToCoors` merge to `*pCurrentNode = StartNode` (2500), and the merge's `StartNode.IsEmpty()` test
(2414) runs for both the call path and the "near enough" path. In ours the first jump threading (before instcombine)
threads the near path past it: its value is known non-empty from the 2394 test or from the `if (StartNode.IsEmpty())`
in front of the call (`-debug-only=jump-threading`: "FOUND condition = i1 false for pred 'if.end10'"), which leaves
StartNode as two i16 phis recombined with a `pkhbt` and spilled. Tried without effect or worse: separate
OriginalNode/StartNode assignments (2391's load has the column of `OriginalNode =`), `StartNode = CNodeAddress()`
or `Set()` in the far block, `GetRegion()`/`OriginalNode`/`pCurrentNode` tests at 2394, two calls (one in the far
block, one in an `else`: SimplifyCFG's sinking is blocked because CVP marks only the far call's `this` nonnull; 1016
bytes). `pStartNode = FindNodePointer(StartNode)` before the 2414 test keeps the test shared (ratio 0.75 to 0.78) but
is 960 bytes and nothing in the line table supports it. 2405's Width conversion has column 153 and `Width` 185: the
node expression in front of `->Width` is 30 characters long (`FindNodePointer(*pCurrentNode)` is 30; unconfirmed).

**Next:** FindNextNodeWandering's StartNode shape (what keeps the near path from being threaded; the size differs,
so it can't go in `config/nonmatching.csv`), then DoPathSearch's spill choice (same size).
