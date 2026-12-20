# 2026-11-04: arm64 for Vehicles and Weapons (wave 8)

**Done (#1909, #1914, #1915, #1916, #1920, #1921):** `Weapon.cpp`, `Explosion.cpp`, `Planes.cpp` and `Trailer.cpp`
link from source on arm64 (their rows are gone from `config/nonmatching-arm64.csv`); `train.cpp` goes from 116 to
118/121 and `Automobile.cpp` from 138 to 139/144. armv7 stays identical and every changed function still matches
there. (`Heli.cpp` was fixed on main by #2015 meanwhile.)

- **`CWeapon::DoDoomAiming`:** `pShotOrigin->z + (TargetZ - pShotOrigin->z) * (ShotDist / TargetDist)` (line 3012's
  columns: the `fsub` at 47, the `fdiv` at 77), as `DoDriveByAutoAiming` already wrote it. The scheduling difference
  the last pass saw (the `.z` load before an `fmul` of the line above) came from the product's operand order.
- **`CPlane::PreRender`:** the skirt lean blends are `fRate*matrix.GetForward().z + (1.0f - fRate)*fAveFwdDiffZ` (and
  the same for `GetRight()`): the `fmul` at 33, the load at 54, the `fmadd` at 56 and the `1 - fRate` at 64 only fit
  that order.
- **`CExplosion::AddExplosion`:** each case's `if (noDamage)` radius/force pair comes first, then the time and the
  propagation rate (arm64 store order; new symptom file `arm64-store-order-puts-an-if-else-pair-first.md`).
- **`CTrailer::ProcessEntityCollision`:** `tools/dwcmp.py --scopes --loclists` showed a lexical block around every
  local (both DWARFs) and `nNoOfCollisions` starting at 0: with `{ ... }` and `= 0` the two saved triangle counts'
  phis come out in the original's order (the quick-path SROA analysis of the last pass wasn't needed). The last
  difference was the test's sense: `if (pColData->m_nNoOfLines == 0) ... = 6; else { loops }` (line table: the 6 on
  the line after the test). Symptom files `arm64-lexical-block-and-zero-initialiser-set-the-phi-order.md`,
  `arm64-inverted-test-orders-a-constant-before-a-phi-copy.md`.
- **`CTrain::ReadAndInterpretTrackFile`:** `int32 fpos, pos;` (the copy loop's two induction variables in the
  original's order); the DWARF's unused `TempVec`..`FirstVector` and `TestColPoint` are declared too (no code).
- **`CTrain::ProcessControl`:** `AbsSpeed` is declared before `BrakingThisFrame` (lines 1022, 1023).
- **`CAutomobile::VehicleDamage`:** `pDamageEntity = GetDamageEntity();` comes after the damage threshold (the
  original loads the piece type and the mass before the entity).

**Learned:**
- The arm64 line table's columns are the quickest lead for a near miss: map each instruction's column onto the
  candidate source text (tabs count one column) and the operand order, statement order or test sense usually falls
  out. They also reveal unspaced text (`(a-b)*(a-b)`, `fRate*x`), so try both spacings when they don't fit.
- Permuting the IR's stores (720 orders of the six stores at the end of `CTrain::CTrain`, through
  `tools/irfunc.py` with values renamed to `%vN`) found no order that matches: the constructor's tail isn't a plain
  IR store order. Arguments and the entry block need names too before moving instructions.

**Next:**
- `train.cpp`: the constructors' last stores (the original stores 0x4f8, status, the linked pointers, the physical
  flags, cruise speed; line 212 has both `AutoPilot` stores, 208 the pointers).
- `Automobile.cpp`: `PreRender` (registers of two values around lines 7472-7491), `ProcessAI`, `ProcessControl`,
  `ProcessControlInputs`, `MakeTyresMuddySectorList`.
- `Vehicle.cpp`: `FlyingControl`, `GetPlaneGunsAutoAimAngle` (the original returns 15.0f from separate blocks;
  separate `return 15.0f;` per case doesn't change ours).
- `WaterLevel.cpp`: `RenderWakeSegment`, `TestLineAgainstWater` (preheader scheduling of hoisted invariants).
