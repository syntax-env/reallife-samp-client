# 2026-11-04: arm64 for Vehicles and Weapons (wave 3)

**Done (#1911, #1912, #1913, #1914, #1915, #1916, #1918, #1920, #1921; batch B2):** the owned functions of the 17
Vehicles/Weapons units still listed in `config/nonmatching-arm64.csv` went from 665/747 to 694/747 matching on arm64.
Seven more units link from source: `door.cpp`, `cargen.cpp`, `Floater.cpp` (#1912 now has no unit left),
`QuadBike.cpp`, `boat.cpp`, `Bmx.cpp`, `BulletInfo.cpp`. armv7 stays identical and every changed function still
matches there; `make ARCH=arm64` is identical. #1919 and #1922 were held by the maintainer; `Bike.cpp`,
`Automobile.cpp` and `Vehicle.cpp` (#1909, #1910, #1917) weren't started.

Every fix follows the arm64 line table (columns) or DWARF, as in the earlier arm64 batches:
- **Statement order** (arm64 keeps the source order armv7's scheduler hid): `CCarGenerator::DoInternalProcessing`
  (`SetStatus` on line 374 before the door lock on 375), `CTrainDoor::Open`, `CBulletInfo::Initialise` and
  `CExplosion::ClearAllExplosions` (store order), `CHeli::ProcessControlInputs` (`SetSteerAngle`, `SetBrakePedal`,
  `SetGasPedal`, `SetIsHandbrakeOn`: the inlined calls' lines 628-631), `CPlane::DoPlaneGenerationAndRemoval`
  (`SetEngineOn` after `CruiseSpeed`, line 2142), the `CWeapon` constructor (`SetFirstPersonWeaponMode` on 132).
- **Operand order from the columns:** `CDoor`/`CTrainDoor::IsFullyOpen` (`Abs(door) >= Abs(open) - 0.5`),
  `CBulletInfo::Update` (`GetTimeInMilliseconds() > m_fTimeExpires`), `CTrailer::SetupSuspensionLines`
  (`-m_fHeightAboveRoad + pModelInfo->GetWheelScale(true) * 0.5f`, with the inline getter the DWARF lists),
  `CPlane::ProcessControlInputs` (steer: `yaw * lock * Max(...)`, column 68/70; the keyboard nozzle as
  `MIN(MAX(0.0f, hyd + step * rate), LIMIT)`), `CWaterLevel::RenderWaterFog`, `CTrain::IsNextStationAllowed`
  (`Level <= stat + 1.0f`: the level is converted before the call), `CBoat::IsSectorAffectedByWake`
  (`fRadius + SemiSize` in both compares, line 1628 column 76, no `+=`).
- **Shapes the DWARF names:** `CBmx::CBmx` uses `CAnimManager::GetAnimationBlock(int32)` (AnimManager.h:156, the
  index sign-extended); `CTrainDoor::Open` writes the open translation out with a local `fTransWhenFullyOpen`
  (line 452); `CQuadBike::ProcessControl` stores the `Pow`s back into `fSpeedMultX/Y` (152-153), computes the two
  turn forces on 155-156 and keeps a `TurnOffset` local (160), with `-1.0f * Up * fTempTurnForceY * m_fTurnMass`
  (three multiplications on line 159); `CWeapon::Update` calls `GetWeaponInfo` in both arms of an `if (pOwnerPed)`
  (3237/3239, so the skill isn't extended); `CBoat::ProcessControlInputs` sets `nPadNum` in an `if`/`else` (754).
- **Chained assignments** (new symptom file): `cBuoyancy::SimpleCalcBuoyancy`, `CHeli::CHeli`.
- `csel` test sense: `CBmx::ProcessDrivingAnims` (`if (pAnimPedal == NULL) pAnimPedal = pAnimSprint;`).
- `CWaterLevel::SetUpWaterFog`: `case2 + case1 + case3` (the original's first add is `case2 + case1`;
  `case3 + case1 + case2` also matches, the columns don't tell them apart). **Unconfirmed.**

**Learned:**
- **The arm64 build has no haptics** where armv7 calls `TouchSense::playBuiltinEffect` (Haptics.h:13 in ours):
  `CWeapon::FireFromCar`, `CVehicle::FireFixedMachineGuns` and part of `CExplosion::AddExplosion` differ only by
  that (arm64 keeps the `FindPlayerVehicle` call and drops the effect). `src/Code/Core/Haptics.h` is in an open
  pull request, so I left it.
- `CHeli::ProcessControl`'s remaining difference is the `x/y/z` phi registers of `CPlaceable::GetUp()`, which the
  original writes over lines 191-192 of Placeable.h (an `if`/`return`), where ours is a one-line `?:`. That's a
  shared header (B4/coordinator); not changed.

**Next:**
- `Trailer.cpp` `ProcessEntityCollision`: `nNoOfTris`/`nOtherNoOfTris` swap registers (declaring them the other
  way round fixes arm64 and breaks armv7), and `nNoOfWheelCollisions = 0` sits in the `m_nNoOfLines == 0` block
  (line 745, three tabs deep like 720-723). Work it from the IR (§5).
- `CPlane::PreRender` (registers around `fAveFwdDiffZ`'s clamp), `CExplosion::AddExplosion` (haptics plus more),
  `CWaterLevel` (4: `RenderWakeSegment` has an `fcvtzs` where ours has `fcvtzu`, a signedness lead), `train.cpp`
  (5), `Weapon.cpp` (`Fire`, `DoDoomAiming`), and the untouched `Bike.cpp`, `Automobile.cpp`, `Vehicle.cpp`.
