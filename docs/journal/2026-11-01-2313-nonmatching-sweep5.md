# 2026-11-01: nonmatching.csv sweep 5 (from sweep 4's ranked list)

## Done

Continued from `2026-11-01-2207-nonmatching-sweep4.md`'s ranked list. #1163 (sweep 4) was open when this session started (it merged during it), so the files
it touches were left alone (`Fire.cpp`, `RQES2Shader.cpp`, `MobileMenu.cpp`, `Sprite.cpp`, `PedAttractor.cpp`,
`VisibilityPlugins.cpp`, `imrascnv.cpp`, `baresour.cpp`): `CFireManager::Update`, `RQ_Command_rqSelectShader` and
`KeyboardControlsScreen` weren't tried. Four entries match and left `config/nonmatching.csv` (`make` identical):

- `CEventDamage::ProcessDamage`: `int iBodyPartToRemove = 0;` (its DWARF `const_value` 0) and two empty cases,
  `case WEAPONTYPE_PISTOL: case WEAPONTYPE_PISTOL_SILENCED: break;`, before the `DESERT_EAGLE` group of the inlined
  `ComputeBodyPartToRemove`'s switch. The line table leaves 11 lines more than that group's labels need, and
  `tools/emptycases.py` finds this placement (or one before `UNARMED`, where there is one spare line): SimplifyCFG
  moves the last case (`EXPLOSION`) into the dropped labels' slot, which puts the inner switch's lookup table (only
  the inlined copy has one) before the random range's constant in the literal pool. The values are a guess. Mechanism
  as `case-label-to-default-reorders-literal-pool.md`. The out-of-line `ComputeBodyPartToRemove` still matches.
- `BuildPixelSource` and `BuildVertexSource` (`RQES2ShaderBuilder.cpp`): every `flags & 0x12` is
  `(flags & 0x10) || (flags & 0x2)`. The compares' columns are 45/46 (the `||`, 39 characters into the condition) and
  `BuildVertexSource`'s line 509 test reuses an `ands` with line 358's column 13 (the first operand's `&`). New
  symptom `flag-test-spelled-as-two-tests-escapes-earlycse.md`. `doAlphaDisacrd` (the DWARF's unused float, constant
  0) is declared too.
- `CCover::DoLineCheckWithinObject`: rewritten with the DWARF's locals (`Point`, `Cross1-3`, `Dot1`, `Dot2`, `W`,
  `Side1-3`, `pTriangle`) and the line table's columns: `pTriangle->m_nIndex1` (796:51), `W = ABS(Dot1) / (ABS(Dot1)
  + ABS(Dot2))` (802: 8, 18, 31, 33), `Point = (Point2 * W) + (Point1 * (1.0f - W))` (803:43 is the `-`), the three
  `CrossProduct`/`DotProduct` pairs (806/807, 809/810, 814/815) and the tests at 799, 812 and 817. New symptom
  `inlined-operator-names-give-vector-scale-order.md`.

DWARF-backed changes that don't match yet (`make` identical, dwcmp cleaner):

- `CShadows::StoreShadowForVehicle`: `else bIsPlayerVehicle = (FindPlayerVehicle(-1, false) == pVehicle);` gives the
  DWARF's `const_value` 0 for `bIsPlayerVehicle` (ours had `=0 =1`); same code. The `pShadowTexture` register
  (r8 vs r11) is left.
- `FxEmitterBP_c::Render` / `RenderHeatHaze`: the DWARF's unused `RwImVertexIndex axisVertexIndices[4]` (lines 595 and
  1295, no location). Same code.

## Tried, no match

- `CAEAudioEnvironment::GetDopplerRelativeFrequency`: `MIN`/`MAX` for the clamps (dwcmp's extra `CMaths::Min`/`Max`)
  gives the same code; `|` between the call and the rest (232 bytes), `|` inside the rest. Not kept. The original
  tests the call's result last (the IR's or-tree has the call last); the time compare's column, 64:44, is one past
  where `||` falls with our spelling.
- `CEventHandler::ComputeEventResponseTask`: `tools/emptycases.py` over the whole switch (lines 502-698, one label):
  no placement matches.
- `CPointLights::RenderFogEffect`: only the reload of r2/r3 differs (after `CalcScreenCoors` in ours, in the latch
  in the original); the sprite path is otherwise identical. A rewrite to the DWARF's locals (`LoopX`, `LoopY`,
  `RandomKey`, `WorldCoors`, ...) wasn't attempted.
- `CPopCycle::PickPedMIToStreamInForCurrentZone`: the columns put the count update on line 851 as
  `CStreaming::ms_NextPedToLoadFromGroup[TypeGroup] = (CStreaming::ms_NextPedToLoadFromGroup[TypeGroup]+1) % ...`
  (store 53, load 56, `+` 104, `%` 108, no space around the `+`), `Tries++` alone at 869 (depth 3, column 9) and the
  loop test at 848 (columns 3 and 20): a `while` loop. Not tried yet.
- `CTouchInterface::Clear`: the original's delta test is one line (1108, columns 30/40/63/75 for the cached position's
  zero test, 8 and 119 for the touch tests), lines 1091-1107 have no code, and `invalidDelta` is a DWARF constant 0.
  Not reconstructed.

## Next: the remaining entries ranked

1. `CFireManager::Update`, `RQ_Command_rqSelectShader` (sweep 4's notes; #1163 has merged).
2. `CPopCycle::PickPedMIToStreamInForCurrentZone`: the `while` loop and line 851's shape above.
3. `CTouchInterface::Clear`: line 1108's single condition.
4. `CPointLights::RenderFogEffect`: the DWARF's locals (21 missing, 13 extra), or the reload placement.
5. `CPlayerPed::ProcessControl`, `CTaskSimplePlayerOnFoot::ProcessPlayerWeapon`, `CWeather::AddRain`,
   `CGarage::TidyUpGarageClose`, `CPad::GetHandBrake` (2808's columns, 6 and 64, don't fit our spelling),
   `CAEAudioEnvironment::GetDopplerRelativeFrequency`, `CShadows::StoreShadowForVehicle` (register only),
   `RtTileRender`, `KeyboardControlsScreen`.
6. Sweep 3's items 10-12 (frame or slot hints only, order or calls-moved only, dwcmp clean), unchanged.
   Worth checking first with the column reading that found this sweep's matches: a compare whose column is far from
   its condition's start is a sign of a differently spelled condition.
