# 2026-11-30: named constants in SaveLoad, Pipes, RwStuff, Ragdoll, Buildings, skeleton and HandObject (#2815)

**Done:**
- From the original's DWARF: `HandObject.cpp`'s mirror type test as `CMirrors::MIRTYPE_SPHEREMAP` (its only enum
  "only in the original").
- Ours (`#define`s): `savegame_overlay.cpp`'s script space sizes (the main script's 270000 bytes, the mission
  script's two 34500-byte halves, the 65000-byte save chunks), the duplicate-object table's and loaded-object
  arrays' sizes; `PC_PlantsMgr.cpp`'s two camera distances; `VisibilityPlugins.cpp`'s sorted list sizes and tail
  distance; `BoneNode.h`'s pool and bone table sizes; `IplStore.cpp`'s pool size and empty index range;
  `skeleton.cpp`'s resource arena size and RsGlobal defaults.

**Decided:** `IplStore.cpp`'s pool size is a local `NUM_IPL_FILES` rather than `CColAccel::MAX_IPLDEFS`: the
original's IplStore unit has no such enum, so using it would add DWARF.

**Left:** the world sector grid (`/ 50.0f + 60.0f`, `119`) that several units share belongs with `Code/Core`'s world
code; the script array loop bounds in `savegame_overlay.cpp` belong with `Code/Control/script.h`.
