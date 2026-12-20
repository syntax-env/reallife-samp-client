# 2026-11-30: named constants in ClothesBuilder and BreakObject (#2815)

**Done:** ours (`#define`s): `ClothesBuilder.cpp`'s bone list length and the texture ignore list's empty slot,
`BreakObject.cpp`'s empty bounding box. Neither unit has a name only in the original.

**Next (this agent's directories, not reached):** most of `src/RWMBR/` (its `x86matbl`, `bamatrix`, `babinwor`,
`native`, `opengllights` and two `nodeOpenGL*AllInOne` units list RenderWare enums only in the original, but each
flag value is already spelled with a same-valued name from another enum, `rpWORLD*` for `rxGEOMETRY_*` and the like,
so which use was which needs the line table), the smaller `OSWrapper/` units (buffer sizes, mostly self-describing),
`Code/Pipes/CustomCarEnvMapPipeline.cpp`, `Code/RwStuff/lights.cpp` and `TxdLoad.cpp`, `Code/Android`, `Code/IOP`,
`Code/Network`, `Code/Bugstar`.
