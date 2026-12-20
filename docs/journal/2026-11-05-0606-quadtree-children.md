# 2026-11-05: CQuadTreeNode's child indices from the DWARF (#326)

**Done**

- `QuadTree.h`: `CQuadTreeNode` gets the DWARF's anonymous enum (`QuadTree.h:17`): `TOP_LEFT` 0, `TOP_RIGHT` 1,
  `BOTTOM_LEFT` 2, `BOTTOM_RIGHT` 3 and `NUM_CHILDREN` 4. `mp_Children` is sized by `NUM_CHILDREN`.
- `QuadTree.cpp`: the eight loops over the children use `NUM_CHILDREN`, both `FindSector`s return the named
  quadrants, and `InSector`'s and `AddItem`'s switches name their cases.
- Checks: `make` is identical, the format check passes, and the unit compiles for arm64.

**Learned**

- The chunk's other units have no literals the DWARF names. Pools.cpp's compile unit has the memory ids
  (`GAME_MEM_ID`...) and object types, but the source uses neither. ps2keyboard.cpp, PtrList.cpp, Range2D.cpp,
  Range3D.cpp, Profile.cpp and references.cpp have none either.

**Next**

- Nothing left to name in #326's decompiled units.
