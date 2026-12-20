# 2026-10-30: Renderer.cpp, PreRender and RenderEverythingBarRoads (#132)

## Done

- `wip/Code/Core/Renderer.cpp` from 39/50 to 41/50 matching functions.
- `PreRender`: the two `FadeDistMult` switches end with an explicit `default: break;`, which stops clang turning
  them into a lookup table (`docs/symptoms/switch-lookup-table-stopped-by-default.md`).
- `RenderEverythingBarRoads`: the DWARF's local is `InCutScene` (line 568), initialised `false` and set when the
  camera mode is 17 or 15 (the draft's `bSniperMode` with an if/else). **Logic fix** in the vehicle loop: the
  original puts a non-boat vehicle in the underwater list when its physical flag bit 27 (`bForceFullWaterCheck` in
  the DWARF) is set and in the sorted list otherwise, a boat in the sorted list when the camera or clump alpha test
  passes and in the underwater list otherwise, and renders it only when the insert fails. The draft tested
  `bIsInWater` and rendered non-boats directly.

## Next

- `ScanSectorList_ListModelsVisible` (LLVM threads the NULL list out of the loop; the original keeps re-testing it),
  `AddEntityToRenderList`, `ScanBigBuildingList`, `RequestObjectsInDirection`, `SetupBigBuildingVisibility` and the
  four with different control flow: see the draft's first comment.
