# 2026-11-06: the order of a unit's enum list shows where a name was used

**Done** (#2240, #2247): naming and intent for Code/Pipes, birds, 2dEffect and RenderWare's driver, texdb, world and
plugin units. Every unit changed now has the original's DWARF enum list, order included. Bytes stay identical on
both builds.

**Learned**
- `tools/cuenums.py` compares the sets of enums. The order says more. Clang 5 creates an enum's debug type the
  first time codegen meets one of its enumerators, so a compile unit's enum list follows the order of first use.
  Static functions and inline bodies are emitted late, so their enums come at the end. Find the unit's
  `DW_TAG_compile_unit` in `llvm-dwarfdump --debug-info lib/armeabi-v7a/libGTASA.so`, list its
  `DW_TAG_enumeration_type` names in order, and diff them against our object's. An enum in another position brackets
  where the original spelled a name and we used a number or another enum's name, or the other way round. Examples:
  - RenderWare's render callbacks test `flags & rxGEOMETRY_PRELIT`, then `flags & (rxGEOMETRY_TEXTURED |
    rpGEOMETRYTEXTURED2)`: RpGeometryFlag appears between RxGeometryFlag and RwRasterPrivateFlag.
  - `_rpMeshOptimise(..., (flags & rpWORLDTRISTRIP) ? rpMESHHEADERTRISTRIP : 0)`.
  - `RwCameraFrustumTestSphere(...) != rwSPHEREOUTSIDE`.
  - batexdb_runtime picks the raster format only after the alpha and format test.
- **An explicit cast to an enum type also creates it** (checked with `tools/cc-debug.sh`): `(RwTextureFilterMode)x`
  puts RwTextureFilterMode into the unit. So an enum at a position with no enumerator nearby can be a cast; d3d8tex's
  were.
- An enum referenced by a member, parameter or typedef comes from a type, not an expression. In that case, look for a
  struct the original emits complete and ours only declares, or emits with fewer methods. Examples:
  - batexdb.h's TextureDatabaseEntry methods, with TextureDatabaseFormat parameters, which reach 18 units.
  - bawines2's unused `rasExt` local, which pulls in `_rwGlRasterExt`.
  - baim3d's RxRenderStateVector, still open.
- A `#define` with an enumerator's name hides the enumerator from every unit after it. baclump.h had
  `#define rpINTERPOLATORDIRTYSPHERE 0x02`. Without it, the seven units the original lists with RpInterpolatorFlag
  get the enum.

**Next**: the leads in the Released comments: native's world sector stubs, babinwor's RpGeometryFlag, batexdb's
TDBAlphaFormat, baim3d's RxRenderStateVector, baintogl's order and p2renderstate's default flags. Also the
line-by-line reads.
