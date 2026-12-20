# 2026-11-04: arm64 wave 3 for Pipes, Renderer and Objects (#1789, #1804, #1870)

**Done**
- 4 more units link from source on arm64: `CustomBuildingRenderer`, `CustomCarEnvMapPipeline`, `Sprite` and
  `CutsceneObject` (their rows dropped from `config/nonmatching-arm64.csv`). In the 16 units of the issues touched
  (Pipes, Renderer, Objects without #1869's), 565 of 632 functions matched on arm64 before and 577 match now. armv7
  `make` and `make ARCH=arm64` are identical.
- `Clock.h` (shared, Core): `GetMinutesSinceMidnight` adds `ms_nGameClockMinutes + ms_nGameClockHours * 60`. The
  line table's columns put the minutes first (`clock.h:48:51`, the `+` at 72, the hours at 75). That fixes
  `CCustomBuildingRenderer::Update`/`UpdateDayNightBalanceParam` and `GetDayNightBalance` (Coronas). Its other users
  (TimeCycle, clouds) are unchanged on both builds.
- `CCustomCarEnvMapPipeline::CustomPipeMaterialSetup`: on arm64 the original skips an env map texture pointer equal to
  `0xCCCCCCCCCCCCCCCC` (MSVC's fill for uninitialised memory); armv7 has no such test. Written as a 64-bit compare,
  `(u_native)pEnvMapTex != 0xCCCCCCCCCCCCCCCCULL`, that folds away on armv7. The spelling is ours (unconfirmed). The
  `passMask = (... && IsTextureUsingEnvMap2FX(...)) ? 2 : 1` on one line gives both builds' code.
  `CustomPipeRenderCB`: `resEntryHeader` and `instanceData` are initialised where they're declared (DWARF lines
  500 and 503).
- `CustomBuildingDNPipeline`: `SwapColors` reads both tables, then `if (nightColors && dayColors)` (line 475 col 18:
  the `&&`). `pluginExtraVertColourStreamWriteCB` writes `sizeof(pInfo)`, which is 8 bytes on arm64. The stream reads
  4 bytes back, which is a bug in the original. `UsesThisPipeline` copies the pipeline into the DWARF's `pPipeline`
  local, then `if (ObjPipeline == pPipeline)`.
- `CSprite::CalcScreenCoors`: `nearClip, farClip` declared on one line, then assigned near first (lines 155, 157,
  158). `RenderOneXLUSprite_Triangle`: `(Multiplier * R) >> 8` (the columns of `*` and `>>`).
- `CCutsceneObject`:
  - The constructor sets status and collision first (inlined at lines 46 and 47), then the rest. It zeroes the union
    as `m_pFrame` (8 bytes, one `stp` with `m_pObj`).
  - `ProcessControl` and `PreRender` test `m_pFrame`, not `m_boneIndex` (`ldr x`).
  - `m_vecMoveSpeed.x = m_vecMoveSpeed.y = m_vecMoveSpeed.z = 0.0f` (columns 21, 40, 59).
  - The lighting blend is `fChangeRate * fLighting + (1.0f - fChangeRate) * m_lightingFromCollision`.
- `CObject::Init`: `SetTypeObject()` first (the DWARF's inline at line 342). The tree's COM is
  `(max.z - min.z) * 0.2f + min.z`. `Init` still differs at the end (see below).

**Learned**
- An arm64-only test against `0xCCCCCCCCCCCCCCCC` that armv7 lacks is a 64-bit comparison of a pointer
  (`docs/symptoms/arm64-only-compare-is-a-64-bit-constant.md`).
- A union of an `int32` and a pointer: arm64's `ldr x` and 8-byte stores show which member the original named.

**Not mine, found on the way:** #1869 (HandObject) and #1887 (Ragdoll) were claimed by zyqvolt while I worked, so
I reverted these fixes (each matched on both builds):
- `CHandObject` constructor: `SetStatus`/`SetUsesCollision` (lines 59, 60) before the two flags (line 62). The unit
  links with it.
- `BoneNode_c::QuatToEuler`: `sy = -matrix[0][2]` on its own line (478, col 7) before `cy = sqrt(...)`. The `else`
  computes two matrix elements on lines 498 and 499, then `cx`, `sx = -...` (501, col 8) and `atan2(sx, cx)`. The
  unit links with it.
- `IKChainManager_c::GetLookAtOffset`: `pOffset->x = pOffset->y = pOffset->z = 0.0f` (z stored first).

**Left**
- `SwapColors`: the original widens the loop counter to 64 bits (`add nuw` in the IR gives it exactly; the DWARF's
  `i` is `uint32`, const 0 only). I didn't find the source that makes IndVarSimplify prove `nuw`.
- `C2dEffect::Roadsign_Get*FromFlags`: arm64 builds a covered 4-entry table, armv7 tests the default. Every source
  with `case 1` matches arm64 and breaks armv7, so look at the switch's condition type.
- `CBirds::Update`: `6 - NumberOfBirds` is computed before `rand` in the original. The add order in
  `GetRandomNumberInRange` doesn't change it.
- `CObject::Init`: the remap pointers' `stp` (line 456) comes before `m_pControlListNode` (460) in the original.
- `IKChainManager_c::LookAt`: the `csel` sense of `m_useTorso ? useTorso : false` (line 1001 col 7). Three spellings
  failed.
- `BreakObject`'s stream functions need `BreakInfo_tSerialize` from `Core/Arch64Serialize.h`, which PR #1965
  changes. The NULL case's size is 4 on arm64.
- The rest of `streaming`, `font`, `PostEffects`, `Shadows`, `specialfx`, `clouds`, `Coronas` and `Object` wasn't
  started.
