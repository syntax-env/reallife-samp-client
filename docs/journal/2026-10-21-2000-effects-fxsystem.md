# 2026-10-21 20:00 — Code/Effects fxSystem, fxUtils, fxWater (chunk #113, part 1)

## Done

- These units now build from source:
  - `fxSystem.cpp`: 55 of 56 functions match. `FxSystem_c::Update` is the same size and comes from the original
    (`config/nonmatching.csv`).
  - `fxUtils.cpp`: 8 of 8 match.
  - `fxWater.cpp`: no code; only its debug info, as for the other empty units.
- Header changes:
  - `AEFireAudioEntity.h`: the constructor and destructor are inline (they have no out-of-line copy).
  - The effect classes befriend `FxSystem_c` and `FxSystemBP_c` where these read protected or private members.

## Learned

- In fxSystem.cpp, `FxManager_c::FxRwMatrixCreate`/`FxRwMatrixDestroy`/`GetFrustumInfo` are called out of line;
  `fxManager.cpp` inlines them. `TestMatrix` is called after nearly every matrix change.
- `FxSphere_c::operator new(size, allocMethod)` takes method 0 from the effects memory pool and anything else from
  `CMemoryMgr::Malloc`. Blueprints use 0; systems use 1 and free with `CMemoryMgr::Free`.
- `FxSystem_c::Init` sets `m_boundingSphere = NULL` after the three flag bitfields. Set before them, the four zero
  stores merge into one `vst1` instead of two `strd`.
- New symptoms:
  - `docs/symptoms/address-kept-in-register-after-sunk-store.md` (with how to spot a sunk store's pointer `phi` in
    the IR);
  - `check-read-before-duplicated-inline.md`;
  - `null-test-first-for-fallthrough.md`.

## Next

- `fxLoad.cpp`, the last unit of chunk #113.
- `FxSystem_c::Update`'s last difference: clang orders the merged `or` of the play-status and distance tests
  differently.
