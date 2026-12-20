# Effects: fxEmitter.cpp (#111)

## Done

- `src/Code/Effects/fxEmitter.cpp`: 24 of 27 functions match, and the unit builds into the identical library.
  `FxEmitterBP_c::UpdateParticle`, `Render` and `RenderHeatHaze` are the same size as the original and take its bytes
  (`config/nonmatching.csv`): `Render` differs in one register, `UpdateParticle` in one folded test (as
  `FxSystem_c::Update`), `RenderHeatHaze` in its registers.
- Headers: `FxEmitter_c` in `fxEmitter.h`; friends for the emitter classes in the effects headers and `CCamera`
  (`m_cameraMatrixOld`); `g_blendFunctions` declared in `fxPrim.h`; `RwIm3DRenderPrimitive` in `baim3d.h`.

## Learned

- Functions are laid out in the order clang first references them, not in source order: `UpdateParticle` follows
  `FxEmitterBP_c::Update`, `CreateParticles` follows `FxEmitter_c::Update`. Writing the source in the DWARF's line
  order reproduces it without tricks.
- `IsFxInfoPresent` sits in plain `.text` (no COMDAT), so it's an ordinary member function that `Render` inlines, not
  an `inline` one.
- `Render` reads `pPrtMat->pos` for the camera distance after `FxRwMatrixDestroy(pPrtMat)` (pool memory, so it still
  reads the identity's zero position, or the flat or camera matrix's). The source keeps the read where the original
  has it.
- New symptoms: `signed-byte-switch-ldrsb`, `call-term-first-loads-after-call`, `copy-pair-sunk-into-one`,
  `global-counter-increments-per-element`, and an addition to `common-prefix-hoisted-above-if`.
- The original carries the new raster in two loop variables in `Render` and `RenderHeatHaze` (both start as NULL and
  are updated together), one compared with `pRaster`, the other passed to the inlined `RenderBegin`. Not found yet
  which source shape gives that; it's all that's left of `Render`.

## Next

- The raster pair above would fix `Render` and probably `RenderHeatHaze`.
- `Code/Effects/fx.cpp` (#110) is the last effects chunk.
