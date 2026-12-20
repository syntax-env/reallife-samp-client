# 2026-10-21 14:00 — Code/Effects fxList, fxMem, fxInterp, fxPrim (chunk #112, part 1)

## Done

- These units now build from source, and all their functions match:
  - `fxList.cpp` (20 functions)
  - `fxMem.cpp` (9)
  - `fxInterp.cpp` (29)
  - `fxPrim.cpp` (10)
- New headers from the references: `fxMem.h`, `fxInterp.h`, `fxInfo.h` (with `FxInfoManager_c`'s methods public),
  `fxPrim.h`. `fxSystem.h` gains `FxName32_t`, which the DWARF shows as an empty struct.

## Learned

- The `FxInterpInfo*_c::GetVal` keyframe loops run from `i = 1` and interpolate between `i - 1` and `i`. Both
  `i < m_numKeys - 1` and `i + 1 < m_numKeys` break the loop guard and latch.
- The key conversions:
  - times: `/ 256.0f`;
  - U255 keys: `/ 256.0f`;
  - 32 keys: `/ 1000.0f` (kept as a `vdiv`);
  - 255 keys: `/ 128.0f`.
- `fxPrim.o` defines `RwBlendFunction g_blendFunctions[11]`. Nothing in the unit uses it, so only `make`'s `.data`
  comparison catches a missing definition.
- An abstract class's deleting destructor is a `trap` (`FxPrimBP_c`, `FxPrim_c`, `FxInterpInfo_c`); the
  derived classes' `D0` tail-call `operator delete`.

## Next

- `fxManager.cpp` and `fxInfo.cpp`, the rest of chunk #112. `fxManager` needs `FxSystem_c`, `FxSystemBP_c`,
  `FxFrustumInfo_c` and `FxEmitterPrt_c`. `fxInfo` has about 30 `FxInfo*_c` classes, each with a constructor,
  `Load` and `GetValue`, and an `AddFxInfo` switch that inlines every constructor.
