# 2026-11-29: DWARF for WaterLevel, cargen, Planes, handlingMgr, Bmx and IplStore

**Done.** Locals and scopes as the original's DWARF, bytes unchanged on armv7 and arm64:

- `CWaterLevel::PreRenderWater` returns early (its locals are at function scope); `RenderWater`'s `TweakDist` and
  `RenderHighDetailWaterRectangle_OneLayer`'s `bSkipThis`, both unused, are `static`: the DWARF lists them at
  function scope with no location though their lines are inside loops
  (`docs/symptoms/a-function-scope-local-with-no-location-is-a-folded-static.md`); `TweakDist`'s value is unconfirmed.
- `RemoveCarGenerators`'s `i` at function scope, `fCarLength`'s initialiser; Planes' `playerId = 0; if (...) = 1;`
  and `CountPlanesAndHelis`'s `pVehicle` at function scope.
- `cHandlingDataMgr::FindExactWord` with the DWARF's names (`bfound`, `len`, `index`, `ptrArray`, `szKeyword`).
- Bmx's `ProcessDrivingAnims` returns after the bunny hop (its anim locals are at function scope), `fWheelieAngle`
  in the player block with its initial `1.0f`, `fSprintSpeedMax` initialised to the BMX limit.
- `CIplStore::FindIplSlot`'s `pIplDef` and `FindRelatedIplSlot`'s `pDot`/`i` at function scope (early returns).

**Learned.** `FindExactWord`'s `len` is at function scope in the DWARF, but declared there (with `index`, or alone)
the loop compiles differently on both targets (the found flag kept in a register across iterations, an `orr`);
declared in the loop it matches. Left in the loop, unconfirmed.
