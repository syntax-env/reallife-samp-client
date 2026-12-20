# 2026-11-03: PedModelInfo.cpp's bone tags and piece types (#396)

**Done**

- `AnimManagerData.h` now has the DWARF's anonymous `BONETAG_*` enum (`AnimManagerData.h:879`, `BONETAG_ROOT` 0 to
  `BONETAG_L_BREAST` 302).
- `PedModelInfo.cpp`:
  - `m_pColNodeInfos` names its bone ids (`BONETAG_*`) and piece types (`ePedPieceTypes`, checked against the
    DWARF: `PED_COL_SPHERE_LEG` 0 to `PED_SPHERE_HEAD` 9).
  - The collision spheres' surface 62 is `SURFACE_TYPE_PED`.
  - The two `RpHAnimIDGetIndex(pHierarchy, 3)` calls take `BONETAG_SPINE1`.
- Checks: `make` is identical, and the format check passes.

**Learned**

- The bone enum has no type name in the DWARF, so it goes into the header as an anonymous `enum`. Other units still
  spell bone tags as commented numbers. Those units belong to other naming chunks:
  - `TaskBasic.cpp`'s effector and pivot tags
  - `PlayerPed.cpp`'s `GetBonePosition(..., 4)`
  - `AnimManagerData.cpp`'s `aBONETAG_ENUM_TAB`

**Next**

- Name those bone tags in their own chunks now that the enum exists.
