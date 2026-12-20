# 2026-11-30: named constants in Code/Effects, Code/Collision and Code/Interiors (#2815)

**Done:**
- From the original's DWARF (`tools/cuenums.py`, "only in the original"): `CColAccel`'s class enum `MAX_IPLDEFS`
  (replacing our `NUM_IPL_DEFS`), `Collision.cpp`'s two tweak floats `DISK_MOVEMENT_HIT` (0.35f) and
  `DISK_NORM_DOTPROD_LIM` (0.77f) as `static TweakFloat`, `SURFACE_TYPE_WHEELBASE` and `SURFACE_TYPE_DEFAULT` for
  `SetSurfaceType*`'s literals, `CPickup::PICKUP_MONEY`/`PICKUP_ONCE` in `Interior.cpp`,
  `CDecisionMakerTypes::DECISION_MAKER_PED_INDOORS` and `CScriptsForBrains::CODE_PED` in `InteriorGroup.cpp`,
  `AREA_MAIN_MAP` in `InteriorManager.cpp`.
- Ours (`#define`s): the effects' camera cull distances, fx file and pool constants, `ProcessColModels`' work array
  sizes, the interior tile grid and group ped counts, the pickup regeneration time.

**Learned:** a block inserted by line number after earlier edits in the same file lands in the wrong place; insert
by anchor text instead.

**Left:** `Collision.cpp` still has `VehicleType`, `ePedPieceTypes` and the cache entries' `COL_CACHE_TYPE_*` enum
only in the original, with no literal that is clearly theirs (the cache types are only case labels here; our
`CACHE_ENTRY_*` defines stay). `CollisionPlugin.cpp`'s `COLLTYPE0..3` enum (the file's own, line 78) has no use we
could pin. `ColModel.cpp`'s memory IDs and `ColStore.cpp`'s enums need `Code/Core` headers.
