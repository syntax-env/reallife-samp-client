# 2026-11-01: pathfind.cpp: AddInteriorLink, CountFloodFillGroups and GeneratePedCreationCoors match (chunk #90)

**Done:** `wip/Code/Control/pathfind.cpp` from 86/94 to 89/94 (funcdiff's count, clang.exe).

- `AddInteriorLink` (was 360 bytes for 112): the slot is tested before the bound,
  `while (ConnectsToGiven[Node1][FreeLink] >= 0 && FreeLink < 6)`. `-debug-only=loop-rotate` showed ours rotated;
  in the matching spelling the first SimplifyCFG merges the `FreeLink++` block into the bound test's, so the latch
  already exits and `LoopRotate::rotateLoop` gives up. The source reads `ConnectsToGiven[Node][6]` when all six links
  are used (the next node's first). The "all at column 2" clue was the i8 compare's sext getting the promoted
  `BR_CC`'s location. Symptom file `search-loop-tests-the-slot-before-the-bound-stays-unrotated.md`.
- `CountFloodFillGroups` (366 for 390): three things from the line table and DWARF. The search's
  `SearchRegion`/`SearchNode` are declared in the `while (1)` body (DWARF block), the region loop is a `while (1)`
  whose end is `SearchRegion++; if (SearchRegion >= 64) return;` (2149 at three tabs) and a found node leaves with
  `goto FoundNode` (no `pSearchNode` test anywhere in the original); the found test is `pSearchNode->Group` (2141's
  column). `SetNext(NULL)` comes before the Group store (2159 vs 2160). The 0x80 select is a fix-up store:
  `pCandidateNode->Group = CurrentColour; if (pCandidateNode->Group == 0) pCandidateNode->Group = 128;`
  (SpeculativelyExecuteBB made it a select; the merged store has line 0). Symptom file
  `store-with-a-line-0-row-merged-from-an-if-and-its-fix-up.md`.
- `GeneratePedCreationCoors` (1436 for 1428): `(bOnScreen && Dist > MinRad && Dist < MaxRad * 2.0f) ||
  (!bOnScreen && Dist > MinRadClose && Dist < MaxRadClose && (CGeneral::GetRandomNumber() & 3) < 2)`. Columns: the
  first `&&` of each line is 11 columns after the condition's start / the `(`, a 9-character operand. Symptom file
  `bool-local-first-in-and-chains-splits-them-at-isel.md`.

**Tried, not solved:** `RecordNodesClosestToCoors` as `while (N < NoOfNodes)` with `if(...) {return;/break;/N =
NoOfNodes;} else {...}`: same code as the for loop; `NoOfNodes = N;` in the empty branch reaches 300 bytes but other
registers and stops Find2NodesForCarCreation from inlining it. `AddDynamicLinkBetween2Nodes_For1Node`: the difference
is how the FreeBlock search's exit value reaches the copy loop (the original subtracts 12 once and spills ToIndex);
not tried further.

**Next:** DoPathSearch and FindNextNodeWandering (registers: `-debug-only=regalloc`), RecordNodesClosestToCoors' loop
(LSR: the original counts down and walks ClosestNodes with a pointer), AddDynamicLink's FreeBlock exit value.
