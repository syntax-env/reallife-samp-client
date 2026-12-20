# 2026-11-06 00:12: the compile units' enums and constants in the ped, event and task units

## Done

Two pull requests, both names from each unit's original compile unit (`tools/cuenums.py`), bytes unchanged on both
builds:

- #2243 (#1627, #1584, #1582, #1635): PedIntelligence.cpp, EventHandler.cpp, Events.cpp, TaskCar.h/.cpp.
- The follow-up (#1643, #1642, #1641, #1659, #1661): TaskJumpFall.cpp, TaskGoTo.cpp, TaskGangs.cpp, train.cpp,
  WaterLevel.cpp.

## Learned

- **A const local's initialiser that names an enumerator puts the enum into the unit's DWARF**, though the local itself
  is folded away (`DW_AT_const_value`). PedIntelligence.cpp's decision-file loader has `const int iFriend = 2;` ...
  `iSad = 5;`, and the original's compile unit has `CEventSource`'s `EVENT_SOURCE_*` and `CTaskSimpleFacial`'s
  `FACIAL_*` with nothing else using them: writing `iFriend = CEventSource::EVENT_SOURCE_FRIEND` and so on makes both
  appear and leaves the locals' constants as they were. So an enum that is only in the original can come from a
  constant local's initialiser, not just from an expression in code.
- **Array bounds in a class don't put an enum into the DWARF**; header arrays can be sized with the enum freely
  (`CDecision`'s, `CDecisionMakerTypes`'). An inline body that uses the enum in an expression does, in every unit
  that emits it: `CDecisionMaker::SetDefault`'s loop went to `MAX_NUM_DECISIONS` only after checking that every unit
  emitting it has the enum in the original (cuenums over every object, before and after).
- **A local the original declares non-const shows in `cuenums` as "only in ours"** ("the original has it as `float`
  with no constant value") and in `dwcmp --types` as `type! ... (const only)`: dropping the `const` fixes both with no
  byte change (Events.cpp's `CalcForcesAndAnims`, TaskCar.cpp, TaskJumpFall.cpp).
- `TaskGoTo.cpp` passed `false`/`true` as `ScanForEventsNow`'s scan type: the CU's `CEventScanner` enum says they are
  `VEHICLE_POTENTIAL_COLLISION_SCAN` and `BUILDING_POTENTIAL_COLLISION_SCAN`. PedIntelligence.cpp's own `iScanType ==
  0` stays a number (its CU lacks that enum).
- `AREA_EVERYWHERE` (the DWARF's `eVisibleArea`, 13) is what Entity.h's `AREA_CODE_ALL` define stands for; only
  Events.cpp was switched (its CU has the enum). Other units should be checked one by one before switching.

## Next

- Comment passes over the AffectsPed/TakesPriorityOver rules (Events.cpp) and EventHandler's other response switches.
- TaskJumpFall's `IN_AIR_PUSH_FRAC`/`IN_AIR_FALLTODEATH_ANIMSTART_VEL` uses, `eSprintType`, `BONETAG_*`; TaskGangs'
  `PT_*`; TaskGoTo's `QT_*` and `MAX_NUM_ROUTE_ELEMENTS`; WaterLevel's `FRUSTUM_*`: in each original CU, uses not found.
