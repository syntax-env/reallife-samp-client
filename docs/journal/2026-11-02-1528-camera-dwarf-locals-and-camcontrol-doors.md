# Camera.cpp: constant locals from the DWARF, and CamControl's door-centre findings

Part of #122 (Camera.cpp, which builds from `src/`). `CCamera::CamControl` (#1199) is claimed by the maintainer,
so its source is untouched; what was found for it is below.

## Done

- Location lists of the unit's matching functions follow the DWARF more closely (`tools/dwcmp.py --loclists`: 150
  differing locals down to 82; no new differences, every function still matches, `make` identical):
  - `CCam::Process_1stPerson`: every local the DWARF gives a constant now has it as its initialiser
    (`MaxHorizontalAngle = DEGTORAD(70.0f)`, `MaxVerticalRotation`/`MaxRotationDown = DEGTORAD(89.5f)`,
    `MaxRotationUp = DEGTORAD(60.0f)`, `DistBack = 0.3f`, `HeightToNose = 0.1f`, `DistToNose = 0.19f`, the step and
    multiplier list on one line as at the original's 4797), and the vehicle part uses `DoorDepthOffSet` (0.08f) and
    `HeightOffSet` (0.62f) for the door position; `pVehicle` (no location in the original) is no longer assigned.
    The function's location lists now agree completely.
  - `CCam::Process_1rstPersonPedOnPC`: the same angle constants, `DistBack = 0.13f`, `HeadToWallDist = 0.0f`.
  - `CCam::LookRight`: `GroundDistance` starts at 0 and is set to `CA_MAX_DISTANCE`, 9 in the boat arm, or 9 in a new
    `else` (original `=0 d12`; the arms' constants fold into the phi, so their dbg.values go). The line depths fit
    (`BoatLookLeftAndRightOffset`, now `= 0.0f`, is declared at depth 3 on 1586, right after the boat arm's first
    line). `Offset` starts as `HALFPI` and is multiplied by the sign (`=1.570796 d11`).
  - Unused locals with constant values: `Process_Editor`'s `Distance = 7.0f` and `ChangeHeight = true`,
    `RotCamIfInFrontCar`'s `AcceptableRange = DEGTORAD(160.0f)`, `TryToStartNewCamMode`'s two `Angle = 0.0f`,
    `Process`'s `DebugFinalFOV = 1.0f`, `Length` and `TemporaryDistanceGround`, `ProcessArrestCamOne`'s
    `DoNotAssert = true`, `AvoidTheGeometry`'s `nCountLoop = 0`, `GetLookAlongGroundPos`'s `fTempMagnitude = 0.0f`.
  - `= 0.0f` initialisers where the original's list starts with `=0`: `LookBehind`'s `GroundDistance`,
    `Process_WheelCam`'s `Angle`, `RotCamIfInFrontCar`'s `DistMagnitude`, `DeltaBeta`, `ReqSpeed`, `ForwardResult`,
    `Process_FollowPed_SA`'s `fGroundAlpha`, `Process_M16_1stPerson`'s and `Process_FollowPedWithMouse`'s stick
    offsets (and `fNewBeta`), `AvoidTheGeometry`'s four, `CamShake`'s three, `Process`'s interpolation locals,
    `Process_Cam_TwoPlayer_InCarAndShooting`'s `DistMagnitude`, `Process_1rstPersonPedOnPC`'s stick values.

## Learned (CamControl, not applied: the issue is held)

- With both NOT APPLIED changes the function is 13360 bytes. Two further changes are supported by the binary:
  1. **The original never reads pDoor2's position.** Its pDoor2 paths are `movs r0, #2; b` (vehicle) and `movs r5,
     #2; vldr s26, =0; b` (ped): no loads. The pDoor1 and target paths load only x and y (`ldrd`), and the DoorFront
     z is `DoorWeAreUnder == 1 ? CenterOfDoorOne.z : 0` with x and y unselected. That is CenterOfDoorTwo = (undef,
     undef, 0): `CenterOfDoorTwo = pDoor2->GetPosition();` isn't there, and both door centres' z is zeroed after the
     find-doors chain (`CenterOfDoorOne.z = 0.0f; CenterOfDoorTwo.z = 0.0f;`; exact lines unconfirmed, the gaps
     before 9295 and 9740 leave one spare line each). So for a garage with only a second door, the original's
     DoorFront and ped camera position use undefined x and y: a real bug to keep in mind for the PC port.
     With it (both garages, both NOT APPLIED changes): 13348 bytes, idiff 0.925, 0.984 by mnemonic (from 0.911 and
     0.973); the ped `pToGarageWeAreIn` chain (9769-9782) and the DoorFront selects then match.
  2. The exit-direction tests are `if (!LOS(first)) { vecTestExitPos = ...; if (!LOS(second)) bFoundExitDirn =
     false; } if (bFoundExitDirn) CenterOfDoorOne = vecTestExitPos;` (one copy, at 9317/9764; the first test is a
     `cbnz` straight to it, the columns fit `if (!CWorld::...`). 13344 bytes, 0.926.
  - What's left after both: CenterOfDoorOne's x and y are integer-typed in the original (`ldrd r9, r6` loads, `vmov
    s, r` before each use), z is a float. SROA gives a slice an integer type when its loads and stores disagree, so
    the original has an i32 access of exactly x and y (a load used only by a store, which InstCombine turns into an
    integer load, would do it); none found yet. That and the `true` constant's register (`r4`, ours `r8`) are the
    rest of the vehicle/ped garage differences.
- `UpdateSoundDistances`' `Inter` (`=0 d0`): `float Inter = 0.0f;` with `if (...) Inter = 0.5f; else Inter = 5.0f;`
  gives the location list but changes the code (360 bytes, original 368); left as it was.
- `LookRight`'s `signForLeftRightSwitch` (`=1 =-1`) didn't move with an initialiser or a one-armed assignment.

## Next

- CamControl (for #1199's holder): apply the two changes above with the NOT APPLIED pair and look for the integer
  access of CenterOfDoorOne's x/y.
- The remaining loclist differences in the unit (`tools/dwcmp.py ... --loclists`), e.g. `Process`'s `Right` and
  `TestTempRight`, `StartTransition`'s syphon tests, `IsItTimeForNewcam`'s max times.
