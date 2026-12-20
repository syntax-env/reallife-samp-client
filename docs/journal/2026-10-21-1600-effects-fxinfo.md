# 2026-10-21 16:00 — Code/Effects fxInfo (chunk #112, part 2)

## Done

- `src/Code/Effects/fxInfo.cpp` from source: 202 of 202 functions match, none taken from the original. It holds:
  - the 32 `FxInfo*_c` classes, each with its constructor, `Load` and `GetValue`;
  - `FxInfoManager_c::AddFxInfo` and the three `Process*Info` functions;
  - `FindClosestPtOnLine`.
- Header changes:
  - `fxInfo.h`: the type codes as `FX_INFO_*` defines (not in the DWARF; the values are from the constructors), and
    the inline `operator new` on every class (`g_fxMan.m_fxMemPool.GetMem(nSize, 4)`).
  - `fxManager.h`: the whole `FxManager_c` and `extern g_fxMan`.
  - `fxSystem.h`: `FxBox_c`, `FxPlane_c`, `FxSphere_c` and `FxFrustumInfo_c`.
  - `FxInfo_c` befriends `FxInfoManager_c`, and `FxManager_c` befriends `FxInfoWind_c` (both read private members;
    unconfirmed how the original allowed it).

## Learned

- A type code's high bits give its group:
  - 0x1000: emission;
  - 0x2000: movement;
  - 0x4000 and up (including 0x8001 smoke): render.
- Each `Process*Info` resets its settings, then loops over one range of `m_fxInfoPtrs`, split by `m_movementOffset`
  and `m_renderOffset`.
- `FxInfoAttractPt_c` scales its pull by `values[0]` and not by `values[3]`, its fourth key (as the original does).
- `FxInfoColour_c` converts through `int32` (`vcvt.s32`), while `ColourRange` and `ColourBright` go through `RwUInt32`
  (`vcvt.u32`). See `docs/symptoms/float-to-byte-signed-convert.md`.
- In `FxInfoGroundCollide_c::GetValue`, the reflection factor only matched when computed in two statements:
  `twoCosTheta = 2.0f * dot; twoCosTheta = values[0] * twoCosTheta;`. The single expression adds the dot product's
  terms in a different order.
- New symptoms: `docs/symptoms/clamp-two-ifs-vmax-vmin.md` and `pointer-fields-reloaded-after-store.md`.

## Next

- `fxManager.cpp`, the last unit of chunk #112. It needs `FxSystem_c`/`FxSystemBP_c` methods, `FxEmitterPrt_c` and
  `RwCamera`'s frustum fields.
