# Renderer leftovers, RWMBR/SDK/src and OSWrapperInt: intent from each unit's enum list (wave 15)

## Done

- #2193 (font, PostEffects, RealTimeShadow, glass, gridref), #2195 (streaming, credits_overlay, nv_file) and the
  RWMBR/SDK/src pull request: names and constants the original's compile units show, comments on non-obvious logic.
- New shared names: `font.h`'s `SUBFONT_*` and `FO_PS2_*` (DWARF anonymous enums), `population.h`'s
  `POP_WORLD_ZONE_*`; `baerr.h`'s `RWERRORCORE` sets `rwID_COREPLUGIN`.

## Learned

- **The enum oracle also catches wrong names.** `badevice.cpp` and `baraster.cpp` had defines `E_RW_DEVICEERROR 0x18`
  and `E_RW_RASTERSTACK 0x15`, but both names exist in the DWARF's `RwErrorCodePlugin_errcore` (`rwdbgerr.h`) with
  other values (2 and 20). 0x18 and 0x15 are `E_RW_SYSTEMREQUEST` and `E_RW_RASTERSTACKEMPTY`. Both compile
  units have that enum in the original, so the code used it there.
- **File-scope constants show up as `DW_TAG_variable` with `DW_AT_const_value`** at the compile unit's top level:
  `JPNPunctCount` (font.cpp), `TEXELOFFSET` (RealTimeShadow.cpp, a `0.0f` UV offset) and the RenderWare logo's
  `LogoRasterWidth`/`LogoRasterHeight`/`LogoImageRatio` (bacamval.cpp). Their decl_line tells where they go, and
  clang only emits them when the code uses them.
- **Names can make clang-format split lines, and `dwcmp` notices.** In `StreamZoneModels_Gangs`, spelling
  `i + 18`/`0` as `POPCYCLE_TYPEGROUPS`/`POP_WORLD_ZONE_DEFAULT` made clang-format split three calls. `dwcmp -a`
  then reported the inlined `GetNumPedsInGroup`/`GetPedGroupPed` as `calls-moved`, because their call lines no
  longer kept the original's spacing. That function keeps its numbers, with a comment. Run `dwcmp` after
  formatting, not before.
- A name an earlier pass added can be one the original didn't write. `glass.cpp`'s `SURFACE_TYPE_DEFAULT` (#2074)
  is an example: the original's glass.cpp has no surface enum, so it's back to `0` with a comment.

## Next

- `streaming.cpp`: the status rename to `STRINFO_*` (across streaming.cpp, FileLoader_overlay.cpp and
  savegame_overlay.cpp) once #2188 has merged. Its compile unit also has `NULL_MEM_ID`, `RQTextureFormat` and
  `TextureDatabaseFormat`, probably from headers or member types rather than literals.
- The other leads seem to come from header member types, not literals: `PostEffects.cpp` (`AssocGroupId`,
  `eVisibleArea`), `RealTimeShadow.cpp` (`RpInterpolatorFlag`), `baim3d`/`nodeOpenGLSubmitNoLight` (render state
  value enums), `batextur` (`TextureDatabaseFormat`) and `batexdb` (`TDBAlphaFormat`).
- `font.cpp`'s `DrawWindow(..., false, ...)` swirls argument becomes `SWIRLS_NONE` once #2117 adds the enum.
