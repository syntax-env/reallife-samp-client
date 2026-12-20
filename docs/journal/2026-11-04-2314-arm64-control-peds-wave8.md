# 2026-11-04: arm64 for Control and Peds, wave 8 (#1882, #1878, #1841)

**Done:** `PedGeometryAnalyser.cpp` links from source on arm64 (37 -> 40/40, row dropped from
`config/nonmatching-arm64.csv`); `Ped.cpp` 153 -> 159/160 and `EventHandler.cpp` 164 -> 166/167 functions on arm64.
armv7 and arm64 `make` identical; every changed function still matches armv7.

- PedGeometryAnalyser `ComputeRouteRoundEntityBoundingBox` (56 bytes long): the path lengths loop to `iPathSize - 1`
  over `[k + 1] - [k]` (`docs/symptoms/arm64-loop-bound-from-the-size-before-its-last-increment.md`); the two plane
  tests add `ds[i]` last (`DotProduct(...) + ds[i]`: line 781's `+` at column 62, `ds` at 64), while the line's `t`
  adds it first (`-(ds[i] + DotProduct(v, normals[i]))`, the original's `fadd s3, s20, s3`).
  `ComputeEntityBoundingBoxCornersUncached`: `OffsetWidth = ABS(OffsetWidth1) + ABS(OffsetWidth2)` (line 518: the first
  `fabs` at column 17 is Width1's). `IsWanderPathClear`: `z` holds the ground height plus 0.5
  (`docs/symptoms/arm64-unlined-fadd-after-the-loop-phis.md`).
- Ped: `CalculateNewVelocity` reads `m_fDesiredHeading` before computing `fMaxHeadingChange` (lines 2167/2169);
  `PositionAttachedPed` clears `m_pGroundPhysical` before `SetIsStanding(true)` (8941, the inlined call at 8942);
  `GetHeadAndFootPositions`: `vecPedHead = pMatHead->pos;` (columns 16 and 28 fit exactly; the cast and
  `RwMatrixGetPos` give another load/store schedule). `ProcessControl`'s haptics block (`FindPlayerPed(-1) == this`,
  `CHaptics::StopContinuousEffect`) has rows only in armv7's line table and arm64 has no `FindPlayerPed` call there, which
  only leaving the block out of the build gives: `#if !defined(__aarch64__)` (the original's macro unconfirmed).
- CPed's constructor: the inlined audio entity constructors assign `m_pParentPed` first. `CAEPedAudioEntity`'s one-line
  body (line 48) has its stores at columns 37, 60 and 91, the `=`s of `m_pParentPed`, `m_bInitialised`,
  `m_pJetPackThrustSound`; `CAEPedWeaponAudioEntity`'s (line 45) at 43 and 66, `m_pParentPed` then `m_bInitialised`
  (body assignments, not mem-initializers). Headers under `src/Code/Audio/` (another batch's): small, from the columns.
- EventHandler: `ComputePedEnteredVehicleResponse` and `ComputeVehicleDamageResponse`'s switch cases `return`
  (`docs/symptoms/arm64-switch-cases-that-return-keep-their-stores.md`).

**Learned:** the original's indentation isn't one tab per level everywhere: in `IsWanderPathClear` and
`GetHeadAndFootPositions` the depth-1 statements start at column 5 (four spaces?), and several `for`s are written without
spaces (`for(i=1;i<iNoOfSamples;i++)`: `i++` 24 columns after `for`). Check a column against another statement of the
same function before reading a shape into it. An IR value moved above others must be renamed and the later numbered
values renumbered (the scratch `irmove.py` of this session did that).

**Left:**
- Ped `AddWeaponModel` (4 bytes short): the original recomputes `this + slot * 32` (`add x8, x19, x8, lsl #5`, line
  6262 column 17, the `pWeapon->m_pWeaponFxSys` test, nested in its own `if` per the columns) instead of reusing the
  type test's; MachineCSE merges ours (both `ADDXrs` identical, the type block the immediate predecessor). A nested `if`,
  a fresh `sext` or a `CWeapon*` base GEP in the IR all still merge. Next: find what keeps two identical `ADDXrs` apart
  (the other block not an immediate predecessor at MachineCSE time?).
- EventHandler `ComputeDraggedOutCarResponse`: the reverse case: the original sinks the stores of the `STEAL_CAR`
  else-if arm (1364), both `ENTER_CAR_AS_PASSENGER` arms (1371/1375) and `DESTROY_CAR` (1382) into one line-0 store, and
  then keeps the `pLeaveCar` block on its own lines; ours keeps each store and tail-duplicates the `pLeaveCar` test.
  SimplifyCFG's sinking allows one conditional predecessor per join, so the original's switch reaches those joins
  differently (an if/else-if chain? fewer conditional edges into the join?). `return`s don't apply (code follows).
  **Corrected:** it wasn't SimplifyCFG but the branch folder, and a case in the wrong place
  (`docs/journal/2026-11-05-0123-arm64-eventhandler.md`).
- Gangs `ChooseGangPedModel` (x22/x23 tie, not changed: moving the `CurrentWorldZone` load and splitting the row GEP in
  the IR don't move it), PedFight `KillPedWithCar`, PlayerPed `KeepAreaAroundPlayerClear`, carctrl's seven: not worked
  this wave (the 2128/2132 journals have their leads).
