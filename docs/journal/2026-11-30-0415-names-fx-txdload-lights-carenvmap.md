# 2026-11-30: names in fxLoad, fxInterp, fxPrim, TxdLoad, lights, CustomCarEnvMapPipeline, text (#2815)

## Done

- `fxInterp.h`: the key tables' fixed-point scales (`FX_INTERP_TIME_SCALE` and one per value class), used by
  `fxInterp.cpp`'s GetVals and `fxLoad.cpp`'s Loads. `fxPrim.h`: `FX_PRIM_MATRIX_SCALE`. `fxLoad.cpp`: the line
  buffer size, and (local, but they belong in `fxSystem.h` and `fxEmitter.h`) the cull distance and LOD scales.
- `TxdLoad.cpp`: ConvertingTexturesScreen's 640x448 layout and the directory size. `lights.cpp`: the light
  multipliers, the day colour blend, the flash period bit and the flash and marker colours.
  `CustomCarEnvMapPipeline.cpp`: the env map sector scale, the shininess tweaks and the pool sizes. `text.cpp`: the
  error string's size.
- None of these units has an enum or constant "only in the original" (`tools/cuenums.py`), so every name is ours.

## Next

- `fxSystem.cpp`'s `/ 256.0f` and `fxEmitter.cpp`'s `/ 64.0f` could use the fxLoad scales once those move to their
  headers.
