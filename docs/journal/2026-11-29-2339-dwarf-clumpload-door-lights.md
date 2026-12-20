# 2026-11-29: DWARF for ClumpLoad, door and lights

**Done.** Bytes unchanged on armv7 and arm64:

- `ClumpLoad.cpp`'s four readers declared `status` and never used it; the original's location lists put each
  `RwStreamFindChunk` result in it (`status = RwStreamFindChunk(...); if (!status)`, the line table has the call and
  the test on separate lines). All four functions now clean, and their line rows closer.
- `CTrainDoor::IsInUse` is an `if`/`else` with the store in both arms: the original's line table has one line for
  the test and the merged store at line 0, and no `fDiff` local.
- `CBouncingPanel::ProcessPanel`'s clamps are `MIN(..., MAX(...))` macros: the DWARF has no inlined
  `CMaths::Min`/`Max` there.
- `AddAnExtraDirectionalLight`'s `SlotToBeAdded` starts at `-1`, as its location list does.

**Left.** `ProcessPanel`'s `fLimit` (no location in the original), `CDoor::Process`'s `fRate`,
`GetAngleOpenRatio`'s accessor calls.
