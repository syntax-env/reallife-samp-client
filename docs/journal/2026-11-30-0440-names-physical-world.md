# 2026-11-30: #2815, the constants in Physical, World, Entity and player

**Done**

- `Physical.h`: `GRAVITY` (0.008f, the speed gravity adds per time step) and `MAX_COLLISION_RECORDS`; Physical.cpp:
  `GRAVITY` in its 7 uses (not in `TEST_ADD_SPEED_IN_DIRN_SHIFT`, a tweak that happens to share the value), the
  sector range check as `WORLD_NUM_SECTORS_X`, and 7 local `#define`s (car alarm, uproot limit, property destroyed,
  object damage impulse, the suspension's time step cap, ApplySpeed's no-cross time).
- `World.h`: the sector, repeat sector and LOD sector arrays' sizes, `WORLD_ORIGIN_SECTOR` and the LOD grid's
  size and offset; World.cpp uses them (sector back to coordinates as `(x - WORLD_ORIGIN_SECTOR) * WORLD_SECTOR_SIZE`),
  `GRAVITY`, and the ground probe's height and not-found value. Entity.cpp's LOD sectors use the LOD grid names.
- player.cpp: the stunt times and the upside-down checks.

All names ours.

**Next**

- `CAR_ALARM_PENDING` (0xffff) and `CAR_ALARM_DURATION_MS` (15000) are local to Physical.cpp; Vehicle.h owns
  `CarAlarmState` and cargen, TaskCarAccessories and Vehicle write the same numbers.
- `GRAVITY` can replace `0.008f` in the Vehicles, Peds and Task units.
