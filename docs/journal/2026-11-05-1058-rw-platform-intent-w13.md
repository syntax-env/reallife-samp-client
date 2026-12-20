# 2026-11-05: intent and naming for RenderWare, wave 13

**Done** (two PRs, bytes and DWARF unchanged in each)

- #2123, RenderWare's world (#1499, #296 closed; #1495, #1497, #1498 in part): `rwRASTERSKIPRENDER`,
  `rwMAXTEXTURECOORDS`, `rpGEOMETRYTEXCOORDSETS`/`rpWORLDTEXCOORDSETS`, `rpWORLDMAXBSPDEPTH` (name unconfirmed) and
  `rpOPENGLMAXLIGHTS` (ours); a stale local `rpLIGHTPOINT` define dropped; six `original bug` notes (native
  geometry size, night boost wrap, world sector colour format, compressed texture coordinate offsets,
  `_rpSkipNonblendRender`, bameshop's tag buffer).
- #2132, the driver and two plugin chunks (#1476-#1478, #1484, #1485 in part): `RwRasterPrivateFlag` names in
  barstate, baintogl and texcreate, `EMU_MATRIXMODE_VIEW` shared from `emuinternal.h`, `offsetof` for the 2D vertex
  attributes, skinmbr's vertex layout commented.

**Learned**

- The compile unit's enum list tells literals from enumerators: clang 5 adds an enum to the unit's DWARF as soon as
  one of its enumerators is named in code (even only as a call argument). barstate's, baintogl's, texcreate's and
  openglpipe's units carry `RwRasterPrivateFlag`, so the original named those flags; the OpenGL pipeline nodes'
  and skinmbr's units have no `RQVertexAttributeType`, so their `emu_ArraysVertexAttrib` indices were numbers (or
  macros) there, and stay numbers with a comment. baworobj's carries `RpLightType`, which showed its local
  `#define rpLIGHTPOINT` was ours. Check with `llvm-dwarfdump --name=<enum> -p lib/armeabi-v7a/libGTASA.so` and the
  `DW_AT_name` of each compile unit listed.

**Next**

- The world, driver and plugin chunks were reviewed through greps (raw offsets, casts, gotos, literals) and reading
  what they found; their pixel conversion code, bameshop's tristripper and the BSP builders weren't read line by
  line.
- Not started this wave: #1481, #1482 (gl2toes2), #1487, #1488 (rq: the shader flag names the 2026-11-05-0820 entry
  lists), #1489-#1493 (src), #1500 (OSWrapperInt). #333 (jpeg naming) looks done (see its comment).
