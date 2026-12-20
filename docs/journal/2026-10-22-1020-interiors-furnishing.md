# 2026-10-25: Interiors chunk #140: Interior, FurnitureManager and InteriorBathroom from source, InteriorBedroom to wip

**Done**
- From source: `Interior` (32 functions, 13.6 KB; two FAKEMATCHes, cleanup issues #451/#452), `FurnitureManager`
  (15), `InteriorBathroom` (no code).
- `InteriorBedroom` (1 of 2) waits in `wip/Code/Interiors/`.
- Headers: `friend class Interior_c` in `InteriorManager_c`, `CPickups::RemovePickUpsInArea`/`GenerateNewOne`/
  `GenerateNewOne_WeaponType`. `make` stays identical.

**Learned**
- Splitting a unit between two forks by source-line ranges works when each copies the other group's inlined helpers
  into its own file and the merge keeps only the owner's copy (inlining doesn't depend on definition order).
- An uninitialised argument keeps its stack slot alive and moves other locals' slots (`FurnishBedroom` passing `d`
  where the original passes `wallId`).

**Next**
- More chunks.
