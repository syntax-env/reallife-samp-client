# 2026-11-05: audio listener camera mode and area names (#297)

**Done**

- `AEAudioEnvironment.cpp`: the three first-person camera cases in
  `CAEAudioEnvironment::GetPositionRelativeToCamera(CVector *, CVector *)` use the existing
  `CCam::MODE_SNIPER`, `CCam::MODE_ROCKETLAUNCHER` and `CCam::MODE_1STPERSON` names. No declarations, types,
  expressions or other cases change. The reverb environment fallback also tests `CGame::currArea` against
  the existing `AREA_MAIN_MAP` name instead of 0.
- Both originals' DWARF confirms the enumerators' values as 7, 8 and 16. For example, armv7 DIEs
  `0x00389c64`, `0x00389c6a`, `0x00389c9a`, and arm64 DIEs `0x003986ac`, `0x003986b2`, `0x003986e2`. `AREA_MAIN_MAP` is 0 at armv7 DIE
  `0x002638d3` and arm64 DIE `0x0026d3a3`; `CGame::currArea` already has type `eVisibleArea`.
- The whole unit compiled with the Windows NDK r15c compiler matches all six functions on both ABIs:
  1,224/1,224 bytes on armv7 and 1,144/1,144 bytes on arm64. Independently compiled before/after objects have
  byte-identical allocated sections (five on armv7, six on arm64) and identical resolved relocation targets,
  offsets, types and addends (36 on armv7, 54 on arm64). The armv7 symbol indices move when naming the area,
  so the raw relocation records differ while naming the same symbols.
- Formatting and `git diff --check` pass. No shared header changes, so unrelated drafts' inputs are unchanged.

**Integration pending**

- Full source/piece library relinks on both ABIs await the fresh upstream `7832a61d` baseline. The PR remains
  draft until those candidate integration checks pass. The existing cache predates main and is not reported as
  a fresh baseline.

**Next**

- #297 remains open for the other audio units and literals. This pass introduces no new names or enum values.
