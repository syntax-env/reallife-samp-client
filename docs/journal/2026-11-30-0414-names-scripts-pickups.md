# 2026-11-30: #2815, the constants in the script units and pickups

**Done**

- `script.h` gets the scripts' array sizes as `#define`s (`MAX_NUM_SCRIPTS`, `SIZE_SCRIPT_SPACE`,
  `MAX_STUCK_CARS`, `MAX_SCRIPT_RESOURCES`... 34 in all, names ours), used in the declarations, the definitions in
  script.cpp and every loop over those arrays in script.cpp and script4, 5, 9, 10, 11 and 12, plus
  `SCRIPT_LOCAL_TIMERA`/`B` (locals 40 and 41) and `FIND_GROUND_Z_BELOW` (a coordinate z `<= -100.0f` asks for the
  ground's height: 71 tests across script.cpp to script13).
- script.cpp: the command word's `SCRIPT_COMMAND_NOT_FLAG`/`SCRIPT_COMMAND_MASK`, the handlers' hundred commands,
  the upside-down time and the mission replay waits.
- pickups.cpp: 25 `#define`s (regeneration times, mine timers, glow and message distances, asset revenue,
  collectables' score and message time).

**Learned**

- The script units' "only in the original" enums (`RwTextureAddressMode`, script4's `CPickup` enum, script9's
  `eFireType`) have no use in our source to put a name on: they come from code we don't have as expressions (a
  header inline, or a value folded into a command handler's switch). They're unchanged.
