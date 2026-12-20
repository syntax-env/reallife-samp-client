# 2026-11-06 09:50: savegame_overlay.cpp's closing pass (#1620)

## Done

- **savegame_overlay.cpp's full read**, in file order, after #2357. Names: the script resources'
  `SCRIPT_RESOURCE_*`, `STRFLAG_*` in place of the old `STREAMING_*` aliases, `STRINFO_LOADED`,
  `NUM_RESOURCE_IDS`, `RANDOM_VEHICLE` for the vehicles the pool load makes, `WEAPONSKILL_STD`,
  `SCRIPT_THING_DECISION_MAKER`/`CLEANUP_DECISION_MAKER`, `MAX_RADAR_TRACES`, the seek calculators' types in
  `CTask::CreateTask`, and our `OBJSAVE_*` defines for `CObjectSaveStructure::m_FlagsNeededByScripts`. Comments on
  the save formats (the mission script area, the swapped buildings' codes, the radar's entry-exit indices, the
  timer wrap, the mission name's cut), and two `original bug` notes (`CPedGroups`' `ScriptReferenceIndex` saved as
  8 bytes, half the array).
- **cuenums is clean**: the float-stat enum was the save's size, `MAX_FLOAT_STATS * sizeof(float)`;
  `CPatrolRoute::MAX_NUM_ROUTE_ELEMENTS` is the constructor's loop over `CAnimNameDescriptor::Clear` (now defined
  in TaskAnims.h). The default constructors' clears become dead stores, so the bytes don't move.
- **dwcmp**: `GetPoolObj`/`GettPoolObjRef`'s locals, `CPedGroups::Load`'s `gped`, the `CreateTask` scopes, and in
  the shared task headers SeekEntity's `Clone` (`CTask *p` and a cast per line: the line table's columns),
  `ControlSubTask`'s `IsSet() &&`, and the entity saves' `GetIsTypePed`/`Vehicle`/`Object` chain in place of a
  switch on `GetType()` (SeekEntity and CarDriveMission). The other units that instantiate them only gain.

## Learned

- **A local in a block of its own that starts at an inlined call**: `if (CPed *gped = GetPoolPed(gslot))` gives
  the block exactly (`CPedGroups::Load`), bytes unchanged.
- **Locals initialised on one line** come out in reverse in the DWARF: `UInt16 loop = 0, number_of_used_slots = 0;`
  lists `number_of_used_slots` first, as the original does.
- **An enum only in the original with no literal to name** may be a size: `MAX_FLOAT_STATS * sizeof(float)` where
  ours had `sizeof(StatTypesFloat)`.
- The task headers' entity loads (`CreateTask`) are one line each in the original (every local on one line): a
  macro the headers spell out. The DWARF's local order there follows it and is left as a hint.

## Next

- Nothing left in #1620 but location-list hints and the one-line macros' call lines (listed in the PR).
