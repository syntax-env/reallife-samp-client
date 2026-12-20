# 2026-11-05: Code/Core and ModelInfo intent: each unit's enums against its compile unit

**Done** (PRs #2197 and this one; issues #1593, #1594, #1598, #1615, #1585, #1606, #1590): listed each unit's enum types
in the original's compile unit and in our object, and moved each unit toward the original's list: literals named
where the original's CU has the enum (`COLLTYPE1-4` and `CFileObjectInstance::FLAG_*` in FileLoader,
`CVehicleAnimGroup::GET_IN...` and `RT_AIR...` added to their headers as the DWARF has them, the camera modes, the
popcycle dimensions, the surface types in `CTempColModels::Initialise`, ...), and our own "names ours" enums the
original's CUs lack (`MODELID_*`, `NUM_MODEL_INFOS`, `NUM_PED_COL_SPHERES`, `COMPRULE_*`) turned into defines.
`Init_overlay.cpp`'s HUD sprite table is the DWARF's `sFilename WeaponFilenames[6]`, not `const char *[6][2]`.

**Learned**
- Slicing one CU out of `llvm-dwarfdump --debug-info lib/armeabi-v7a/libGTASA.so` (3.5 s, 525 MB of text) works
  better than the split pieces: a piece's `.debug_info` can't be parsed on its own (its abbreviation offsets point
  into the whole `.debug_abbrev`). CU names use backslashes (`..\Core\FileLoader.cpp`); match on the base name.
- `tools/dwcmp.py --inlined` also catches inlined accessors the original doesn't have (`GetType`, `SetStatus`,
  `GetIsTypeVehicle`, `CMaths::Min` for a `MIN`): the original read `m_info.nType` directly in `Entity.cpp`.
- `CPopCycle::Initialise`'s counters (the DWARF's names) are the other way round from what they count: `Time` runs
  over the 20 zone types and `Zone` over the 12 times of day.

**Next**
- `Streaming.h`'s `STREAMING_NOTLOADED...` are the DWARF's `STRINFO_NOTLOADED, STRINFO_LOADED,
  STRINFO_LOADREQUESTED, STRINFO_LOADING, STRINFO_LOADING_LARGEFILE`: every unit inlining `HasModelLoaded` carries
  our names. `ABORT_PRIORITY_*` is an enum in the original's CUs, not in ours.
- `Camera.cpp` (#1590), partly done: `Camera.h` gained the DWARF's `NO_ONE`/`SCRIPT_CAM_CONTROL`/`OBBE_CAM_CONTROL`
  and `MOVIECAM0...NOT_IN_OBBE_MODE_YET` (placed before `CarZoomLevel`, away from #2178's hunk), and the look
  directions, fades, bones and switch styles are named. Its CU still names ~20 enums ours doesn't (`FRUSTUM_*`,
  `FADING_*`, `FOLLOW_CAR_*`, `PED_MAX_ZOOM_*`, `SCRIPT_ZOOM_*`, `ZOOMING_*`, `TARGET_STANDARD`, `AIMWEAPON_*`,
  `eArrestCam`, ...). `hud.h` lacks `HUD_FIST...HUD_END`. `Stats.cpp` (#1601) waits for #2117's stat enums.
