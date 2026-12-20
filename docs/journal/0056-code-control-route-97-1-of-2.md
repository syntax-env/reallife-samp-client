# 2026-10-20: Code/Control Route (#97, 1 of 2)

**Done**

- `Code/Control/Route.cpp` (the pool `operator new`/`delete` of `CPointRoute`, `CPatrolRoute` and `CNodeRoute`) builds
  from source. 117 units now build from source.
- `roadblocks.cpp` (the rest of #97) is in progress. `Init`, `ClearScriptRoadBlocks`, `GenerateRoadBlocks`,
  `RegisterScriptRoadBlock` and `ClearSpaceForRoadBlockObject` match. `GetRoadBlockNodeInfo` is the same size and
  differs only in register allocation. `GenerateRoadBlockPedsForCar` and `CreateRoadBlockBetween2Points` aren't written
  yet.

**Learned**

- To compare one function while others are still stubs, a stub must keep its side effects and use its arguments
  (`asm volatile("" :: "r"(&arg) : "memory")`). Otherwise clang inlines it, deletes its calls (an empty function is
  side-effect free) or stops computing its arguments, and the caller's code shrinks.

**Next**

- The rest of `roadblocks.cpp` (#97).
