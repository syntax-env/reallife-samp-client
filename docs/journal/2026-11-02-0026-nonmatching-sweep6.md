# 2026-11-02: nonmatching.csv sweep 6 (from sweep 5's ranked list)

## Done

Continued from `2026-11-01-2313-nonmatching-sweep5.md`'s ranked list (on #1172's branch; #1172 was still open, so
the files it touches were left alone: `fxEmitter.cpp`, `Events.cpp`, `Shadows.cpp`, `cover.cpp`,
`RQES2ShaderBuilder.cpp`). Three entries match and left `config/nonmatching.csv` (`make` identical):

- `CPopCycle::PickPedMIToStreamInForCurrentZone`: the Tries loop is `while ((!bHappy) && Tries < count)` with
  `Tries++;` as the body's last statement (line 869) and `if (bHappy) return MI;` after it; `bool bHappy = false;`
  at its declaration (setting it before the loop gives the same code). The bHappy test's column, 848:20, is the
  `&&` after the parenthesised `(!bHappy)`. The old `for` loop hoisted all eight `ms_pedsLoaded` loads, the original
  three. New symptom `partly-hoisted-invariant-loads-from-a-while-loop.md`.
- `CPointLights::RenderFogEffect`: `float ScaleX, ScaleY;` declared in the block of the spotlight loop's
  `CalcScreenCoors` call (the DWARF's scope for them, line 524) instead of the `FogPos` block, and `RecipZ` the
  `const float` the DWARF declares in both success blocks (527, 593). The light pointers' reload moved to the
  original's join block. New symptom `address-taken-locals-scope-moves-a-reload.md`.
- `FxSystem_c::Update`: the replay test is `if (m_distToCam < cullDist && prevDistToCam >= cullDist)`: at line 964
  the compare the original runs first (`prevDistToCam`) carries column 31, the `&&` after the 22-character left
  operand, and `m_distToCam`'s load and compare column 8, the condition's start. New symptom
  `and-column-on-the-operand-tested-first.md`.

DWARF-backed change that doesn't match yet (`make` identical, dwcmp clean where it listed an extra
`CVector2D::operator=` and constructor):

- `CTouchInterface::Clear` (ratio 0.940 -> 0.973): `invalidDelta = LIB_PointerGetButton(ndx, 0) ==
  OSPS_ButtonPressed;` (line 1088: the call at column 19 is `invalidDelta = ` at three tabs; the compare moves to the
  condition and the local stays `const_value` 0), one condition at line 1108 and the zero delta stored as `.x`/`.y`
  floats (the original inlines no `CVector2D` constructor there; ours had selected the delta in integer registers).
  Left: the original tests cached x, cached y, the int x, the button, then y; every order of the three terms
  (positive or negated, `if`/`else` or `?:`, `x == 0 && y == 0` or `x != 0 || y != 0`) merges x and y
  into one `orrs`. The release loop's `m_pWidgets` loads (lines 1131/1132) differ too.

## Tried, no match

- `CFireManager::Update`: the original tests `TotalWeight != 0` first (368:35, the float test on line 0); every
  spelling and nesting of that condition tried (`!= 0`, `> 0`, bare, either order, nested ifs, `&`) gives the same
  `and` with the float test first. Swapping the `BiggestFire`/`BiggestStrength` assignments changes nothing. The
  DWARF lists `R2`/`G2`/`B2` (lines 371-373) at function scope, first: not explained.
- `CAEAudioEnvironment::GetDopplerRelativeFrequency`: `Get_Just_Switched_Status() == 1` goes from ratio 0.58 to 0.83
  (the call's test still first); `|` between the call and the time test, or everywhere, is worse (216-232 bytes).
  Not kept.
- `CMonsterTruck::ProcessEntityCollision`: the original's locals (567-572) and the `return` (634:3) are in a block
  from line 567 to the end, one tab deeper; the block alone gives the same code, with the wheel test written ratio
  first (as the original tests it) 0.954 but 636 bytes. Not kept.
- `CPlane::ProcessFlyingCarStuff`: the original's `if (fDamageRatio > 0.0f ...)` block (811) is a sibling after the
  `nDamageLevel > 0` block, not nested in it; same code. Not kept.
- `CWeather::AddRain`: the code from line 1270 on is one block deeper in the original (depth 3: `rainAlpha`'s
  update, `fxMults`, `RoughPos`); wrapping it gives the same code. Line 1211's columns (the conversion at 40, the
  multiply at 55: `CWeather::Rain * 2.0f` starts 11 columns later than after `const int32 Splash_Num = `) point at
  another spelling of `Splash_Num`.
- `CPad::GetHandBrake`: 2808's columns fit `if(FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_BMX && ...`
  (`if(` with no space, the `&&` at 64): the order the draft has. Not resolved.
- Not tried: `RQ_Command_rqSelectShader` (graft can't take the pushed-register change), `KeyboardControlsScreen`
  (scheduling only).

A throwaway script compared every nonmatching function's locals' lexical-block depth with ours (what
`lexical-block-depth-shows-a-misplaced-scope.md` describes by hand); it found the `RenderFogEffect`,
`FxSystem_c::Update`, `ProcessEntityCollision`, `ProcessFlyingCarStuff` and `AddRain` differences above, and also
`CPlayerPed::ProcessControl` (`vec2DMoveSpeed`, `WepType`, `fAbsDiff`, `fCamHeading` one level deeper in the
original), `CPedGeometryAnalyser::GetIsLineOfSightClear` (ours one deeper), `CAnimBlendAssociation::UpdateBlend`
(`fBlendStep` one deeper in the original) and `_rwOpenGLNativeTextureReadD3D8`. Locals with no location (or
constants) sit at function scope in the original's DWARF whatever their block (`R2`, `DOUBLE_WHEEL_POS_MULT`,
`FORCE_CROUCH_RELOAD_ANIMS`): ignore those. Worth folding into `tools/dwcmp.py` as a `depth:` note.

## Next: the remaining entries ranked

1. `CTouchInterface::Clear`: the x/button/y test order, then the release loop's `m_pWidgets` loads.
2. `FxEmitterBP_c::UpdateParticle` (#1172's file): its note says "as `FxSystem_c::Update`"; read its condition's
   columns the same way.
3. `CFireManager::Update`: the `TotalWeight` test first, then the phi orders and constants.
4. `CAEAudioEnvironment::GetDopplerRelativeFrequency` (`== 1` closer), `CMonsterTruck::ProcessEntityCollision`
   (ratio first plus the block, 2 bytes long).
5. The scope-depth differences above (`CPlayerPed::ProcessControl`, `GetIsLineOfSightClear`, `UpdateBlend`).
6. `RQ_Command_rqSelectShader`, `KeyboardControlsScreen`, `CPad::GetHandBrake`, `CWeather::AddRain`
   (`Splash_Num`'s spelling), `CTaskSimplePlayerOnFoot::ProcessPlayerWeapon`, `CGarage::TidyUpGarageClose`,
   `RtTileRender`, `CShadows::StoreShadowForVehicle`.
