# 2026-11-03: cheat.cpp's stat indices named (#390, part)

Session: ai_2.

**Done**

- `cheat.cpp`'s seven `SetStatValue` calls with indices in the DWARF's stats enum (120-343, `Stats.h`, added in
  #1410) use its names: `UNDERWATER_BREATH_STAMINA`, `DRIVING_SKILL`, `FLYING_SKILL`, `BIKE_SKILL`, `CYCLE_SKILL`,
  `TIMES_ARRESTED`, `PEOPLE_KILLED_BY_PLAYER`. `make` stays identical.

**Learned**

- The float stats (0-119: 21-23, 30, 69-81 here) have no enum in the DWARF. Naming them would mean invented names
  marked unconfirmed.

**Next**

- #390: the float stat indices, the weapon model IDs and the `[111]` array sizes.
