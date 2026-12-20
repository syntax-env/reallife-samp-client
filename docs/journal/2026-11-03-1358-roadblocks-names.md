# 2026-11-03: roadblocks.cpp constants from the DWARF (#319)

**Done**

- `CRoadBlocks`' roadblock cars: `new CAutomobile(ModelIndex, 1, true)` is `RANDOM_VEHICLE` (the constructor's
  `CreatedBy`), and `AutoPilot.Mission = 0` / `TempAction = 0` are `MISSION_NONE` / `TEMPACT_NONE` (autopilot.h's
  enums from #1467).

**Learned**

- Left as literals, with no DWARF names: the vehicle and ped model indices, `GetWeaponInfo`'s skill level 1 (no
  skill enumerators in the DWARF), the fire's and kill task's numeric arguments.

**Next**

- #319's other files.
