# 2026-11-02: nonmatching.csv sweep 7 (from sweep 6's ranked list)

## Done

Continued from `2026-11-02-0026-nonmatching-sweep6.md` (#1180 was open while this ran, so its files
`TouchInterface.cpp`, `fxSystem.cpp`, `PopCycle.cpp` and `PointLights.cpp` were left alone and `CTouchInterface::Clear`
wasn't tried; #1180 merged before the rebase).
Five entries match and left `config/nonmatching.csv` (`make` identical), one of them a FAKEMATCH removed:

- `FxEmitterBP_c::UpdateParticle`: two fixes. The rotation's `m_randR` is tested as `m_randR < 128.0f` and the second
  arm is `(m_randR - 128.0f) / 128.0f` (the conversion before the branch carries the condition's line and the
  member's column: new symptom `integer-member-compared-with-a-float-constant.md`; the old integer subtraction gave
  the same values, other code). The water test is `if (movementInfo.hasFloatInfo && waterFound)`: the `&&` at column
  33 is on the test run first (sweep 6's `&&`-column symptom), and the bare `waterFound`
  (not `== true`) keeps the two tests in separate blocks; with `== true` every order gave the merged
  `it ne; cmpne`.
- `FxEmitterBP_c::Render`: `RenderBegin`'s `currRaster` is the DWARF's `void *` (ours `RwRaster *`), so the
  compare uses the `i8 *` copy of the new raster (new symptom `inline-helper-local-type-picks-the-phi-copy.md`).
  Also from the DWARF's block depths: the alpha test is `if (alpha < 0.0f) { prtPtr = GetNext(prtPtr); continue; }`
  rather than an `if (alpha >= 0.0f)` block (same code; `early-continue-shows-as-shallower-blocks.md`).
  `RenderHeatHaze` went from 0.924 to 0.970 with the same `void *` (note updated; see the ranked list).
- `CFireManager::Update`: `R2`/`G2`/`B2` (unused, at function scope with no location in the DWARF though declared on
  lines 371-373 inside the shadow block) are `static UInt8`: as plain locals their dead allocas changed mem2reg's
  phi order, which swapped registers in both group loops and, through Reassociate's ranks, put the
  `TotalStrength > 4.0f` test before `TotalWeight != 0` (the `TotalWeight` test sweep 6 couldn't move with any
  spelling of the condition). Found with `tools/m2rorder.py --search 23,19` (it proposed adding 3 phi-allocas, which
  pointed at allocas in the wrong place). The never-read `GroupCenter` is zeroed through a `CVector` temporary
  instead of copied from `m_Fires[BiggestFire]` (the copy also reorders the phis); summing weighted positions into
  it on the blank line 359 gives the same code. New symptom `unused-block-locals-at-function-scope-are-statics.md`.
  **Correction to sweep 6's journal** (on #1180's branch): locals with no location at function scope are not to be
  ignored: they are function-local statics (`R2`, and probably `DOUBLE_WHEEL_POS_MULT`, `FORCE_CROUCH_RELOAD_ANIMS`,
  the `SKIRT_*` constants, `CustomPipeRenderCB`'s `i`).
- `CAnimBlendAssociation::UpdateBlend`: the DWARF's block around everything but the final `return true` (fBlendStep's
  scope, `+0xa..+0x8a +0x90..+0xa8`) gives the clamp's store its own return; the `__builtin_expect` FAKEMATCH is gone
  (closes cleanup #803). New symptom `block-ending-before-the-final-return.md`.

## Tried, no match

- `CPlane::PreRender`: the six `SKIRT_*` constants as `static float` / `static const float` (the DWARF has them as
  plain `float` at function scope, no location): same code. Not kept.
- `CVehicleModelInfo::PreprocessHierarchy`: `DOUBLE_WHEEL_POS_MULT` as `static float`: same code (the frame size is
  the difference). Not kept.
- `CCustomCarEnvMapPipeline::CustomPipeRenderCB`: `static int i;` (function scope, no location in the DWARF) and the
  inlined `_rpMatFXSyncEnvMap1Data`'s missing `CoordU`/`CoordV` locals (dwcmp `inlined-missing`, lines 263-264)
  as unused floats: same code. Not kept.
- `CPlayerPed::ProcessControl`: the DWARF's block from the `pPad` test (+0x7b8, line 917) to the end of the
  `vec2DMoveSpeed` code (+0xa6a, before line 1018), which holds `vec2DMoveSpeed`: a bare block there gives the same
  code. Not kept.
- `FxEmitterBP_c::RenderHeatHaze`: the raster-change block's order (`RenderBegin(pNewRaster)` then
  `pRaster = pNewRaster`, as in `Render`) and the test's operand order: no change.

The sweep-6 scope-depth script (`scopecmp.py`, run with `python3 -I`) found the `Render` and `UpdateBlend` scopes;
the function-scope no-location locals it listed turned out to be statics, not noise.

## Next: the remaining entries ranked

1. `CTouchInterface::Clear` (sweep 6's notes; free now). Its `invalidDelta` is `DW_AT_const_value` 0 in the DWARF,
   so the button test may not be stored in it at all: read line 1088's column-19 call with that in mind.
2. `FxEmitterBP_c::RenderHeatHaze` (0.970): the first inlined `RenderBegin` keeps `pRaster` in r10 and r6 where ours
   spills it, and the pRaster/pNewRaster stack slots are swapped (phi order; try `tools/m2rorder.py`).
3. The function-scope statics not yet tried for their own differences: `CTaskSimplePlayerOnFoot::ProcessPlayerWeapon`
   (`static bool FORCE_CROUCH_RELOAD_ANIMS`, unused in our draft: is it used in the original?),
   `CCustomCarEnvMapPipeline::CustomPipeRenderCB` (the `and` operand order: phi order with `useEnvMap`).
4. `CAEAudioEnvironment::GetDopplerRelativeFrequency`, `CMonsterTruck::ProcessEntityCollision`,
   `CPedGeometryAnalyser::GetIsLineOfSightClear` (ours one block deeper), `CPlayerPed::ProcessControl`
   (block placement tie).
5. `RQ_Command_rqSelectShader`, `KeyboardControlsScreen`, `CPad::GetHandBrake`, `CWeather::AddRain`,
   `CGarage::TidyUpGarageClose`, `RtTileRender`, `CShadows::StoreShadowForVehicle`.
