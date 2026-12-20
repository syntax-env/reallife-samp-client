# 2026-10-21 08:00 — Code/Renderer/PointLights.cpp and PlayerSkin.cpp

## Done

- `src/Code/Renderer/PointLights.cpp` from source (chunk #74): 6 of 7 functions match; `RenderFogEffect` is the same
  size and comes from the original (`config/nonmatching.csv`). `pointlights.h`: `InitForFrame` is inline.
- `src/Code/Renderer/PlayerSkin.cpp` from source: 6 of 6. `PlayerSkin.h` has the class.

## Learned

- `FogSizes` is a file-scope `static const float[8]`; clang promotes it into `RenderFogEffect`'s literal pool and
  keeps its `_ZL8FogSizes` symbol, as in the original.
- `RenderFogEffect` has no locals in the DWARF, but the frame layout still shows the scopes: `GroundZ` lives in the
  point-light case and the screen scales after the inner `FogPos`
  (`docs/symptoms/frame-larger-function-scope-local.md`).
- The fog fade `1.0f - (CamDist - 7.5f) / 7.5f` compiles to `(CamDist - 7.5) / -7.5 + 1.0` (InstCombine moves the
  negation into the constant), as does `AddLight`'s `1.0f - (x - 0.75f) * 4.0f`.
- `RenderFrontendSkinEdit` renders `RpClumpRender(NULL)`: a file-static clump pointer that nothing in the unit writes
  folds to `NULL`, frame read at address 4 included. Its vectors are copied to the stack because they aren't
  `const` (`docs/symptoms/const-local-not-copied.md`).
- `GetSkinTexture`'s two `sprintf` calls share one call site in the original, so both pass `pName`, the fallback name
  included.

## Next

- `occlusion.cpp`, the last unit with code in chunk #74.
