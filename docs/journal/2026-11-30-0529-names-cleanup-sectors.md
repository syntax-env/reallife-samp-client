# 2026-11-30: #2815 cleanup: World.h's sector grid names outside Core's World.cpp

**Done** (the cross-directory part of #2815): the units that convert coordinates to world sectors by hand
(`x / 50.0f + 60.0f`, clamped to 119 or 120) use World.h's names (#2835/#2846): `WORLD_SECTOR_SIZE`,
`WORLD_SECTOR_OFFSET`, `WORLD_MAX_SECTOR_X`/`_Y` for the 119 clamps and `WORLD_NUM_SECTORS_X` and a new
`WORLD_NUM_SECTORS_Y` for the 120 ones (some units clamp to 120, one past the last sector: kept as written).
Collision, pedpath, Camera's `Source` limits, Core's Renderer.cpp (its `WORLD_TO_SECTOR` macro, the sector centres
and `ConstructPtrList`'s bounds), World.cpp's leftovers, Entity.cpp's `SECTOR_FROM_COORD`, PedDebugVisualiser,
PedIntelligence, Population, PC_PlantsMgr, TaskJumpFall, cover, Automobile, Vehicle, WaterLevel and train. The
Audio, FrontEnd and Renderer directories follow in another pull request.

**Checks:** `make` and `make ARCH=arm64` identical; `tools/cuenums.py --brief` over the changed objects shows no
"only in ours"; `tools/format.sh --check` clean.
