# 2026-10-21 18:00 — Code/Effects fxManager (chunk #112, part 3)

## Done

- `src/Code/Effects/fxManager.cpp` from source: 28 of 28 functions match, none taken from the original. It holds
  `TestMatrix`, every `FxManager_c` method and `g_fxMan`. Chunk #112 is complete.
- Header changes:
  - `fxSystem.h`: `FxSystemBP_c` and the whole `FxSystem_c`.
  - `fxEmitter.h`: `FxEmitterPrt_c`.
  - Each of these and `FxPrimBP_c` befriends `FxManager_c`, which reads their private members (unconfirmed how the
    original allowed it).

## Learned

- `FxManager_c::FxRwMatrixCreate`, `FxRwMatrixDestroy` and `ReturnParticle` are members. Their callers inside the
  class still call them through `g_fxMan` (`g_fxMan.FxRwMatrixCreate()`), as the GOT loads of `g_fxMan` show.
- `TestMatrix`'s zero-vector fixes only match with each axis's `1.0f` stored before its last `0.0f`:
  - `up`: `y = 1; x = 0; z = 0`;
  - `at`: `x = 0; z = 1; y = 0`.
  The order decides which register holds which constant.
- `CalcFrustumInfo` builds the sphere centre in a local `RwV3d` (`RwV3dScale`, then `RwV3dAdd(&dw, &dw, &pos)`) and
  copies it. Storing each component straight into `m_frustumInfo` makes clang reload the camera matrix after every
  store.
- New symptoms: `docs/symptoms/shared-return-true-block.md` and `degree-constants-pi-3-14159.md`.

## Next

- Other open chunks.
