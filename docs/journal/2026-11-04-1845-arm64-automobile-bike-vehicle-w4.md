# 2026-11-04: arm64 for Automobile, Bike and Vehicle (wave 4)

**Done (#1909, #1910, #1917; batch B2):** the three big Vehicles units went from 413/446 to 437/446 functions matching
on arm64 (`Bike.cpp` 62 → 69/69, `Automobile.cpp` 134 → 138/144, `Vehicle.cpp` 217 → 230/233). armv7 stays
identical (every changed function still matches there), and `make ARCH=arm64` is identical. No unit links yet:
`Bike.cpp` has every function matching but fails on its `.rodata` (see Learned), the other two have functions left.

Every fix follows the arm64 line table (columns, inlined calls' lines) or DWARF:
- **Statement order and shape from the line table:** `CAutomobile::SetBusDoorTimer` (an `if (nStatus == 0)`/`else`
  assigning `m_nBusDoorStart`, then `m_nBusDoorTimer = m_nBusDoorStart + nTime`: one inlined `GetTimeInMilliseconds`
  per arm, no local), `CVehicle::UpdateWinch` (early `return`, `RopeZOffset` set in an `if`/`else`, the rope read as
  `CRopes::aRopes[RopeIndex]` with no `rope` local, one line `winch * length - (float)(Int32)(winch * 32) * segment`,
  then `FixedAtNode`), `CVehicle::ReduceVehicleDamage` (early return, `if`/`else` for the 0.95/0.42 factor),
  `CVehicle::CanPedEnterCar` (a `vecCarUp` local, the up test nested in `if (type != BIKE)` with
  `z <= 0.1f && z >= -0.1f`), `CBike::PlaceOnRoadProperly` (`Cos`/`Sin` right after the `ATan`, lines 5366-5368),
  `CBike::ProcessControlInputs` (gas before brake in every pedal pair, so the identical blocks tail-merge; the comedy
  steer as an `if`/`else` of `+=`), `CVehicle::ProcessDrivingAnims` (the no-steer branch first, each branch ending in
  its own `if (pAnimRev)`).
- **Operand order from the columns:** `CVehicle::DoHeadLightEffect`/`DoTailLightEffect` (`(dotProd * k) * (dist /
  -150 + 1)`; `(1 + dist / -150)` as the second factor also matches, **unconfirmed** which), `CBike::DoBurstAndSoft
  GroundRatios` (`fSinkRatio * Max(...) * (len - susp) / len`), `CBike::ProcessControl` (`0.2f*m_fMass*0.008f*` with
  no spaces: columns 25, 26, 33), `CBike::ProcessRiderAnims` (`fForwardSpeed > ... * 1.5`), `FindUpgradeCB`
  (`pAssoc->id == upgrade`).
- **Shapes the DWARF names:** `CVehicle::FillVehicleWithPeds` loops `i` from -1 (`pPassengers[i]`, the door for `i`;
  the original compares `i + 181 == 180`), `CAutomobile::DoHoverSuspensionRatios` reuses `vecLineEndPos` for the
  water point and sets its `z` before `SetPosition` (no new local, the `z` store is `SetPosition`'s),
  `CVehicle::AddSingleWheelParticles` builds `sparkDir` as `CVector(x, y, z + 2.5f)` (line 6936 column 22),
  `CBike::SetupSuspensionLines` computes the bound radius once into `fLength` (the 3 inlined `Magnitude`s are all
  on line 581; `fStart` also matches, **unconfirmed** which), `CAutomobile::ProcessSwingingDoor` indexes
  `Door[DoorID]` in the bonnet test.
- **Chained assignment:** the inline `CAutoPilot()` (autopilot.h, in `CVehicle`'s constructor): `LastTimeMoving = LastTimeNotStuck =
  ...` (inner store first; columns 18 and 37), which fixed the `CVehicle` constructors.
- **Conversions** (new symptom file `arm64-float-conversion-sign-shows-the-cast-width.md`): `(uint8)` for the burst
  ratios' random range (was `(uint32)`), `(uint32)` in `CVehicle::GetBodyDirtLevelUInt8` (was `(uint8)`).
- Declaration order: `CBike::ProcessRiderAnims` declares `fLeanFwdBlend, fLeanLeftBlend` (the other way round),
  `CVehicle::CarHasRoof` returns from an inner `if`.

**Learned:**
- **`Bike.cpp` doesn't link because of `tools/split64.py`, not the source:** our object has a `.rodata.cst8` pair
  `{0.003f, 0.006f}` (a `cond ? a : b` lowered to a two-entry table indexed by the condition, in
  `CBike::ProcessControl`), which the original merged with an earlier object's identical pair (the original loads it
  from `.rodata+0x3509c`). `split64.py`'s `_constant_pools` only rebuilds pools of entries loaded whole, so the earlier
  object's pair stays plain `.rodata` and ours isn't merged: `.rodata` grows by 16 bytes. The other cst8 pairs of the
  piece (its 32-byte `.rodata`, align 16) are the same kind. Needs the maintainer (tool change).
- Our `Bike.o` also emits weak copies of `CEntity::SetIsStatic` and `CVehicle::FlagToDestroyWhenNextProcessed` that
  the piece has as undefined (earlier objects own them): COMDAT, expected.

**Next:**
- `Vehicle.cpp`: `GetPlaneGunsAutoAimAngle` matches both builds with one `case X: return 15.0f;` per model and the
  cases in an order found by search (425, 476, 464, 576, 487, 497, 520, 564, 447, 548; no single move from sorted
  order works), so not applied: it would need a FAKEMATCH. `ApplyBoatWaterResistance` (the original SLP-vectorises
  the dot product's y/z products: `fmul v3.2s`), `FlyingControl`.
- `Automobile.cpp`: `ProcessControl`, `ProcessControlInputs`, `PreRender`, `ProcessAI`, `VehicleDamage`, and
  `CPed::MakeTyresMuddySectorList` (one stack reload in the other case of the FAKEMATCH'd `pCar0..3` copies: try their
  declaration order).
