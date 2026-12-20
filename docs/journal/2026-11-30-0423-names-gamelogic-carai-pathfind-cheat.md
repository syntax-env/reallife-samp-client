# 2026-11-30: #2815, the constants in gamelogic, carai, pathfind and cheat

**Done**

- gamelogic: 16 `#define`s (restart radius, passed time, countdowns and fades, the two-player distances, focus
  help delays, skip distances, `ABOVE_MAP_Z`) and `NUM_WEAPON_SLOTS` in `gamelogic.h` for `SavedWeaponSlots`.
- carai: the wanted-level tests (`GetWantedLevel() < 3`...) as the `eWantedLevel` values the unit already uses, and
  11 `#define`s (stuck and stopped times, the cops' get-out time and distance, the head-on ram distance).
- pathfind: `PF_UNLIMITED_DIST` (999999.9f), `PF_NO_PATH_DIST` and `PF_NO_INTERIOR` in `pathfind.h`, the regions'
  load radii and the nodes' random offset in pathfind.cpp.
- cheat: `CHEAT_STRING_LENGTH` and `CHEAT_MIN_TESTED_LENGTH` in `cheat.h`.

All names ours. Model indices stay numbers (#2817).

**Learned**

- An enum the unit's DWARF already has (here `eWantedLevel` in carai) can replace the numbers it's compared with at
  no DWARF cost; one it lacks would show as "only in ours", so `NUM_WEAPON_SLOTS` is a `#define` rather than
  `eWeaponSlot`'s last value.
