# 2026-10-31: pathfind.cpp: FindNodeClosestToCoors matches, shapes from dwcmp (chunk #90)

**Done:** `wip/Code/Control/pathfind.cpp` from 85/94 to 86/94 (funcdiff's count).

- `FindNodeClosestToCoors` (was -4): the DWARF has `SetEmpty` inlined at 3776, below the declarations, and no
  constructor: `CNodeAddress ClosestNode;` then `ClosestNode.SetEmpty();` (the constructor's store is dead). Matches.
  Symptom file `setter-on-a-default-constructed-local.md`.
- `DoPathSearch` (was -4, now the original's size): `pCandidateNode = FindNodePointer(CandidateNode)` once, at 1855,
  right after the IsRegionLoaded test (ours called FindNodePointer in the WaterNode test and again in the body), and
  `CurrentRoughDist` declared before `CurrentHashValue`. The DWARF's locals and inlined calls now agree; what's left
  is register allocation (pDistance in r4 so two exits share one tail, `this`'s spill slot below StartCoors').
- `FindNextNodeWandering` (same -4): the line table has `if (StartNode.IsEmpty() || !IsRegionLoaded(StartNode))`
  (the `||` at 2414:26) with the empty-result branch first (SetEmpty at 2416) and `pResultNode->SetEmpty()` after the
  Sin/Cos (2429); restructured, same bytes.
- `GeneratePedCreationCoors`: `DensityWeAreLookingFor` is initialised at its declaration (GetRandomNumberInRange at
  2657), `TestDistSqr = TestDist * TestDist` (2665; `OuterRingDistSqr` has no location in the DWARF) before the
  region lookup (2669). `RecordNodesClosestToCoors`' `N` is declared at its loop (4019); `AddInteriorLink`'s local is
  `FreeLink`. Same bytes.

**Learned:** `tools/dwcmp.py -f` on every near miss first: it found all of the above in one pass. In
GeneratePedCreationCoors the original's unsimplified tests (`eor #1; cmp #1`, `and #2; cmp #1; bhi`) look like
SelectionDAGBuilder's FindMergedConditions leaves of an `and`/`or` chain that reached ISel, where ours is speculated
into `orr`s earlier; not solved.

**Next:** DoPathSearch's and FindNextNodeWandering's register allocation (`-debug-only=regalloc`: in DoPathSearch
the first decisions are `this` (vreg96) to r4 and the x/y/GraphType copies evicting each other), AddInteriorLink's
unrotated loops, the GeneratePedCreationCoors condition.
