# 2026-11-29: DWARF for Vehicle, Automobile, train, Bike, boat, Trailer, Heli and Floater

**Done.** Made these units' locals say what the original's DWARF says, bytes unchanged on armv7 and arm64
(`tools/dwcmp.py --types --scopes --loclists` per unit, `--inlined` not worse, the line table's row order not worse
for any changed function):

- Initialisers the location lists start with (`=0`, `=1f`, `=0.02f` before the local's first register):
  `ProcessWheel`/`ProcessBikeWheel`'s stop speeds, `BladeColSectorList`, `FlyingControl`'s `fTailPlane`,
  `fMaxMag`, `fSpeedDampingScale` and `fRotorRotationSpeed` (the `else x = C;` arm folded into the declaration),
  `ProcessBoatControl`'s `fSpeedSteerMod`, the nitro `nBoosts`, `DoHeadLightBeam`'s `tilt`; Automobile's
  constructor `fMaxAngle`, `AddMovingCollisionSpeed`, `VehicleDamage`'s side force and offset,
  `ProcessBuoyancy`'s unused `fTemp`/`radius`, `FindWheelWidth`'s `fWidth = 0.25f; fWidth *= ...`; boat's
  `fSpeed`, `fBoatCamDistSqr = -999.9f`, the wake radii, `ModifyHandlingValue`'s `fSign = -1.0f; if (bPlus) ...`
  (the location list shows the value the `if` doesn't set first); Heli's `playerId = 0; if (...) playerId = 1;`.
- Scopes: early `return`s where the original's later locals sit at function scope (`RemoveRandomPassenger`,
  `TowTruckControl`, Trailer's `ScanForTowLink`, which also gains the DWARF's unused `pFoundEntity`), and the
  reverse, a statement wrapped in an `if` where the original has a block (`AddNearbyPedAsRandomPassenger`'s loop
  and door code, `DoTrainGenerationAndRemoval`'s body after the timer test, Floater's `CalcBuoyancyForce`, Bike's
  wheelie code). `SkipToNextAllowedStation`'s teleport moves into the station loop's `if` (its `Level` block
  encloses `Distance`'s). Switch cases without braces where the original's case locals live in the switch's block.
  One loop counter at function scope where the DWARF has one (`ResetSuspension`, Trailer's suspension lines).
- `AddNearbyPedAsRandomPassenger`'s enter-car tasks in the DWARF's line order (driver first, `iSide == 0`).
- The train pool loops declare `i` with its initialiser after `pVeh`, as the DWARF's lines have them.

**Learned.**

- `DoTrainGenerationAndRemoval`'s `CamFromTrackToCreateTrain`/`SearchFreq` take the original's location lists
  (no constant ranges) when written as two ternaries, but the original's line table has the `if` (one row of ten
  instructions at the `if`'s column), so the ternaries were left out: the rows check is the tie-breaker.
- `bPartOfPlayerTrain |= x;` against `if (x) bPartOfPlayerTrain = true;` gives `const=0` against the original's
  `=0 =1` with the same bytes, as the earlier entries found for other flags.

**Left.** Register-allocation shapes in `FlyingControl`, `ProcessBoatControl`'s `bBoatInWater`, `InflictDamage`'s
`nHitTyreChance`, Automobile's `SetRandomDamage`, `HydraulicControl` and `ProcessControl` limits, Bike's
`ProcessEntityCollision` block (the original's block opens after the first `if` with nothing in the line table to
say why), Trailer's constructor block with an unused `pModelInfo`, `OpenDoor`'s `bClosedAtStart`.
