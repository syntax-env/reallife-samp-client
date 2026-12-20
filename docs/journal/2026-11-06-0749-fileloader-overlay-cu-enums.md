# FileLoader_overlay.cpp's CU enums (#1605)

**Done**: `tools/cuenums.py` listed 10 enums in the original's compile unit for `FileLoader_overlay.cpp` that ours
didn't use. 8 of them are now used, and nothing is only in ours:
- the three functions' local `PathTypeEnum` (`LOADING_PED_PATH`/`CAR`/`WATER`), declared in LoadObjectTypes,
  ReloadPaths and LoadScene as the DWARF has them, with `pathType` left an `int32` (its DWARF type);
- the file's own `COLLTYPE1..3` (FileLoader_overlay.cpp:3060, three values, separate from FileLoader.cpp's four);
- `OB_COL_DEFAULT`/`FENCE`/`GRENADE` for CObjectData::Initialise's `m_nCollisionSpecial`;
- `RACE_*`, added to population.h (the DWARF's anonymous enum at population.h:62), for FindPedRaceFromName;
- `STRFLAG_DONTDELETE` and `POPCYCLE_TYPEGROUPS` in CStreaming::Init.

**Learned**: in the original's unit, `RwTextureAddressMode` comes only from `CSprite2d::SetAddressingUV`'s
declaration in sprite2d.h (a member our sprite2d.h lacks), and `MemInfo.h`'s `NULL_MEM_ID...` enum has no reference
at all. Neither is a literal in this file.

**Next**: adding `SetAddressingUV`'s declaration to sprite2d.h (it would bring the typedef into every unit that
includes it, so check with cuenums across them); MemInfo.h's IDs.
