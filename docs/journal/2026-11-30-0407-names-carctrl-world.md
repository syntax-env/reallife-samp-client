# 2026-11-30: #2815, the constants in carctrl and the world's sector grid

**Done**

- `World.h` gets the sector grid's names (`WORLD_SECTOR_SIZE`, `WORLD_SECTOR_OFFSET`, `WORLD_MAX_SECTOR_X`/`_Y`,
  `WORLD_NUM_SECTORS_X`; ours), used by `CWorld::GetSector` and wherever carctrl, Entity, Physical, World and player
  turn a coordinate into a sector (`x / 50.0f + 60.0f`, clamped to 119). Other directories' units still write the
  numbers: they can use these names now.
- carctrl: about 55 `#define`s (names ours) for random cars' creation and removal distances and delays, the mad
  driver chase delays, placing a car on the ground, lane offsets, slowing down for peds, bends and aircraft timers;
  `CGame::currArea == 0` is `AREA_MAIN_MAP`, the unit's own spelling elsewhere.

**Learned**

- carctrl's DWARF lists no enum or constant only in the original, so every name here is ours.
- Model indices stay numbers (#2817).
