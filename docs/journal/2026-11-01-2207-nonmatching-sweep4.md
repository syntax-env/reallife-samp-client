# 2026-11-01: nonmatching.csv sweep 4 (from sweep 3's ranked list)

## Done

Continued from `2026-11-01-2124-nonmatching-dwcmp.md`'s ranked list, leaving out the files #1157 touched (cover.cpp,
TouchInterface.cpp, Pad.cpp, garages.cpp, Shadows.cpp, ...: open until the end of this session). Four entries match and left
`config/nonmatching.csv` (`make` identical):

- `CVisibilityPlugins::RenderObjNormalAtomic`: the DWARF's locals (`pAtomMatrix`, `result`, `len`, `dotProduct`,
  `RwV3dDotProduct(&result, RwMatrixGetUp(...))` on its declaration line) and the test written dot product first,
  `dotProduct < -0.3f * len && len > 8.0f`: line 820's columns (multiply 24, `&&` 30, `>` 37) only fit that order
  (with `-.3f` spelled as four characters); LLVM evaluates `len > 8.0f` first either way, but only this order gives
  the original's loads.
- `_rwRGBAFromImage8`: the DWARF's `palette` and `useSize` locals (lines 107-108), the four sums zeroed as statements
  (lines 109-112, no rows), `size *= 2` (line 131, column 10) and `cur` bumped in the inner loop
  (`&palette[*cur++]`; `cur` has no location, LSR folds it into `pixel + x`). New symptom
  `pointer-local-without-location-bumped-in-a-loop.md`.
- `CSprite::RenderBufferedOneXLUSprite`: `CSprite::m_bFlushSpriteBufferSwitchZTest = false;` before the arrays'
  declaration (lines 340 and 349). New symptom `statement-before-a-local-arrays-declaration.md`. On the way,
  `GetZVal` got its DWARF locals (`ScreenZ` rescaled on line 72, `ZVal1`, `ZVal2`, `WVal = -ScreenZ`, line 83's
  `(ZVal2 - ZVal1) / WVal`); it and the other inlined copies still match.
- `CPedAttractorManager::RegisterPed`: `attractors.Add(pAttractor)` in every case (the DWARF has the inlined `Add`
  at the first and last cases' lines, 1520 and 1556) and `default: break;`. New symptom
  `one-call-per-case-tail-merged.md`.

DWARF-backed changes that don't match yet (`make` identical, dwcmp cleaner):

- `CFireManager::Update` (ratio 0.825 -> 0.942): `CVector Coors(Sin * distAway, Cos * distAway, 10.0f); Coors +=
  TheCamera.GetPosition();` (lines 240-241; dwcmp's missing `CVector` constructor, columns 37 and 68 are the two
  multiplies), the condition split into `if (pEnt && pEnt->m_nFlags.bDontCastShadowsOn)` / `if (bGroundFound &&
  Coors.z > 0.5f)` (lines 252/254; new symptom `and-chain-split-over-nested-ifs.md`), the group test reading
  `m_Fires[BiggestFire].m_vLocation` in the loop (the original reloads it there; `GroupCenter` keeps no location),
  `MIN` for `Size` (line 374 column 17) and the colours computed in the call (line 379; `R2`/`G2`/`B2` declared on
  371-373 but unused). Left: two loops' phi orders (BiggestFire/C, TotalWeight/C swap registers; `m2rorder.py
  --search` finds no single change) and MachineLICM hoisting other float constants.
- `RwResourcesAllocateResEntry`: RenderWare's shape from the DWARF, `RwBool exhaustedOptions = FALSE; while
  (!exhaustedOptions) { RwLLLink *end, *cur; if (fits) { allocate ...; return entry; } free from freeEntries, else
  usedEntries, else exhaustedOptions = TRUE; }` (the `end`/`cur` scope covers the allocation; `exhaustedOptions` is
  const 0 in ours too), owner stored before size (398/399). Same register problem as before: ours keeps the globals'
  base in one register across the latch, the original the engine pointer and the offset.
- `RQ_Command_rqSelectShader`: `uniformIndex = -1` (its DWARF constant). Testing only `uniformID >= 0` at line 407 (the
  row has no `ct` compare: `RQCT_Attribute` reaches its case through the undefined `uniformID`, line 400's `cmp r1, #7`
  jumps straight there) takes it to ratio 0.92, but the function then saves r10 instead of r11 and `graft.py` can't
  take an `.ARM.extab` unwind entry that differs, so it isn't in. If someone gets the register right, that is the
  original's (undefined-behaviour) shape; the PC port will want the `ct == RQCT_Attribute ||` guard back.
- `GetTexture`'s local is `ret` (the DWARF's name; dwcmp's hint on `KeyboardControlsScreen`'s constructor).

## Tried, no match

- `RwResourcesAllocateResEntry`: test written four ways, `end`/`cur` order, the first free through `entry`, `for`
  instead of `while`: all the same code.
- `RQ_Command_rqSelectShader`: the ct pop as `while ((ct = pop) != MAX)`, `for (;;) { pop; if (MAX) break; }`, a
  `for` with the pop as increment, and a pop before and at the end of a `while`: all 4 bytes longer (the loop isn't
  rotated as in the original, whose two pops both come from line 469).
- `BuildPixelSource`: `doAlphaDisacrd` is a `float` constant 0 from line 103 on (unused); the literal-pool swap was
  not looked at further.
- `RxLockedPipeUnlock`: the `node` local of `CalcUnlockPersistentMemSize` was tried in an earlier session (comment at
  the top of `p2define.cpp`).

## Next: the remaining entries ranked

1. `CFireManager::Update`: the two group loops' phi orders (see above), then the constants.
2. `RQ_Command_rqSelectShader`: the `uniformID >= 0` shape plus a loop form that rotates like the original's (pop at
   469 in both the preheader and the latch) and keeps r11.
3. `CPointLights::RenderFogEffect`: 21 missing locals, 13 extra (the draft's locals aren't the original's).
4. `CPopCycle::PickPedMIToStreamInForCurrentZone`: line 848/869 shape, `bHappy` constants (sweep 3).
5. `CPlayerPed::ProcessControl` (one `GetPlayerData` missing, two extra), `CTaskSimplePlayerOnFoot::
   ProcessPlayerWeapon` (inlined accessors missing).
6. `CWeather::AddRain` (an extra `CVector` constructor), `CEventHandler::ComputeEventResponseTask` (`iSpotTime`),
   `CEventDamage::ProcessDamage` (`iBodyPartToRemove`), `RtTileRender`, `KeyboardControlsScreen` (scheduling only
   now), `BuildPixelSource` (`doAlphaDisacrd`).
7. Files #1157 touched (merged now): `CCover::DoLineCheckWithinObject` (missing `Point`, `Cross1-3`, `W`,
   `Side1-3`, `pTriangle`), `CTouchInterface::Clear`, `CPad::GetHandBrake`, `CGarage::TidyUpGarageClose`,
   `CShadows::StoreShadowForVehicle`, `CAEAudioEnvironment::GetDopplerRelativeFrequency`.
8. Sweep 3's items 10-12 (frame or slot hints only, order or calls-moved only, dwcmp clean), unchanged.
