# 2026-10-19: PC_PlantsMgr.cpp and its overlay (#64)

**Done**

- `Code/Pipes/PC_PlantsMgr.cpp` (33 functions: the plant and procedural-object triangle cache) and
  `PC_PlantsMgr_overlay.cpp` (6: the mobile `Initialise`, `ReloadConfig` and `CPlantSurfPropMgr::Initialise`) build
  from source; the library is identical with 83 units from source. gta-reversed's `PlantMgr.cpp`,
  `PlantLocTri.cpp` and `PlantColEntEntry.cpp` gave the logic. The mobile build drops the rendering (`Render` is
  empty, the `Dbg*` functions return true) and the texture and model loading in `Initialise`.
- New headers: `Pipes/PC_PlantsMgr.h`, `Pipes/PC_GrassRenderer.h`, `Objects/ProcObjects.h`, `Core/SurfaceTable.h`,
  `Collision/Collision.h`, `Collision/ColTriangle.h`, `RwStuff/TxdStore.h`; `RpAtomicGetFrame`, `CWeather::Wind`
  and the `CMatrix` overload of `TransformPoints`.
- `CEntity::IsInCurrentArea` compares `CGame::currArea` first: the code tests 13 first, but only that source order
  gives the original's block layout and hoisted loads.

**Learned**

- Four more symptom rows: constant-argument calls for partial inlining, short-circuit operand order, list unlinks
  that test the stored head, and component zeroing for vector stores.
- The global `CRGBA m_AmbientColor` registers no destructor although `~CRGBA() {}` is user-provided: GlobalOpt drops
  `__cxa_atexit` calls to empty destructors, so an inline empty destructor is consistent with the original.

**Next**

- More unit chunks.
