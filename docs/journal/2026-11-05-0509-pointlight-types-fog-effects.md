# 2026-11-05: point-light types and fog effects from the DWARF (#387)

**Done**

- `PointLights.cpp` names its light types and fog effects with `pointlights.h`'s DWARF enums (anonymous there,
  `pointlights.h` lines 40 and 41): `PLTYPE_POINTLIGHT` 0, `PLTYPE_DIRECTIONAL` 1, `PLTYPE_ANTILIGHT` 2,
  `PLTYPE_ONLYFOGEFFECT_ALWAYS` 3, `PLTYPE_ONLYFOGEFFECT` 4 in `GenerateLightsAffectingObject`, `GetLightMultiplier`
  and `RenderFogEffect`'s switch; `FOGEFF_ON` 1 and `FOGEFF_ALWAYS` 2 in `RenderFogEffect`.
- `occlusion.cpp`: `COcclusion::ProcessBeforeRendering`'s `CGame::currArea == 0` is `AREA_MAIN_MAP` (`eVisibleArea`).
- Checks: `make` is identical, the format check passes, both files compile for arm64.

**Learned**

- The enums were already in the header; only their uses were still literals. Every value was checked with
  `llvm-dwarfdump --name=...` against the binary.

**Next**

- Particle.cpp and ParticleMgr.cpp get named once they are decompiled (#387 stays open for them).
