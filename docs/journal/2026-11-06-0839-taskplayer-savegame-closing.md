# TaskPlayer.cpp closed, savegame_overlay.cpp's float loads (wave 19)

## Done
- #2345 (Closes #1645): TaskPlayer.cpp's closing read. Shapes from the line table (an `operator/=` and an `if` clamp
  in `PlayerControlFighter`, one `pAnim` in `PlayerControlDucked`, a brace-less last case group in
  `ProcessControlInput`, `fReqZSpeed`'s steps in `ProcessSwimmingResistance`), comments, one `// original bug:`.
- #2357 (Part of #1620): savegame_overlay.cpp's `LoadDataFromWorkBuffer<float>` loads, pool accessors,
  `GetCurrentSlotVersionNumber` (GenericGameStorage.h), `GetJustIndex_NoFreeAssert`'s local (Pool.h), DWARF locals.

## Learned
- **The original writes `if(` with no space** in places (TaskPlayer.cpp, savegame_overlay.cpp): a condition's first
  column is then tabs+4, not tabs+5. Check both when reading a statement off the columns.
- **A local declared in the last case group without braces** sits in the switch body's lexical block, which encloses
  the earlier cases' blocks. When dwcmp's `nest!` says the original's block of a case local encloses the other cases'
  locals, drop the braces around the last case group (legal C++: no label follows the initialisation).
- **Statements split for the clamp's operands show in the columns:** `-SWIM_BUOYANCY_BOB_SPEED_LIMIT*CTimer::...` at
  col 59/124 identified a `fReqZSpeed = x / ts;` line before the `Max(Min(...))` one; no spaces around `*` there.
- **`LoadDataFromWorkBuffer<float>` on integer and bool fields** (LoadBriefs, LoadObjectPool, CPools::Load,
  LoadAfter, CTheScripts::Load) is the original reading through float pointers; the DWARF types the fields as
  integers and the saves use the integer instances. It's harmless (bytes are copied) and is now written as the
  original did, marked `// original bug (harmless)`.
- Location-less constant locals (`FORCE_CROUCH_RELOAD_ANIMS`, `TEST_PLAYER_BLEND_RUN_FROM_DUCK_SPEED`) can show at
  function depth in the original even when their lines put them inside a block: dwcmp's `scope!` on them is a hint.

## Next
- #1620: the full line-by-line read of savegame_overlay.cpp, and the items its PR lists.
