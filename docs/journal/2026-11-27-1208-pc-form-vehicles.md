# 2026-11-27: PC forms where mobile can't tell, vehicles and control (#2718, #2719, #2727 to #2731)

## Done

Applied the PC form of each site in seven issues the PC project filed (maintainer's ruling, 2026-11-27):

- #2718 (pickups.cpp, `CPickup::Update`): the plain arm's test nested, `if (ABS(z diff) < 2.0f)` then
  `if (dist2D < 1.8f) bPickedUp = true;` (the bribe arm keeps its `&&`; the issue names only the plain arm).
- #2719 (carctrl.cpp, `CCarCtrl::TestCollisionBetween2MovingRects`): the four "too late" arms set only
  `MinValN = 1.0f;`; the four "moving away" arms keep both stores.
- #2727 (DamageMgr.cpp, `CDamageManager::GetDoorStatus(int32)`): `uint32 r = DT_DOOR_MISSING;`, `r = ...; break;`
  per case, `default: r = DT_DOOR_MISSING; break;`, one `return r;`. The cases stay in Android's order (RF, RR, LF,
  LR): the issue says PC's LF, RF, LR, RR order wasn't measured against libGTASA.
- #2728 (Automobile.cpp, `CAutomobile::VehicleDamage`): `0 == (CGeneral::GetRandomNumber() & 3)`.
- #2729 (Planes.cpp, `CPlane::ProcessControlInputs`): `MAX(0.1f, 1.0f - fSpeed)`.
- #2730 (Vehicle.cpp, `CVehicle::DoHeadLightEffect`): `colR = colG = ...;` chained in the four arms.
- #2731 (WaterLevel.cpp): `bInInterior == bWaterInInterior` (four tests in `MarkQuadsAndPolysToBeRendered`);
  `TheCamera.DistanceToWater = 0.0f; TheCamera.HeightOfNearestWater = TheCamera.DistanceToWater;`
  (`FindNearestWaterAndItsFlow`); `if (Y1 < Y3)` and the X1 == X3 arms' last vertex `X3, Y3, P3`
  (`SplitWaterTriangleAlongYLine`).

`make` and `make ARCH=arm64` both identical. Each changed unit compiled from main's text and from the new one: the
same funcdiff counts, `dwcmp -a --loclists --inlined --types --scopes --frame` the same but for line shifts, and
`lines.py --obj --cols` the same rows (line numbers aside) for every changed function. One DWARF gain:
`CDamageManager::GetDoorStatus(int)` had dwcmp's `missing: r`; it now has the original's local `r`.

## Learned

- DamageMgr's `r` was the one site here whose PC form also brings our DWARF closer to libGTASA's; the rest are
  equal either way, as the issues say.

Nothing left out; none of the sites carried a FAKEMATCH marker.
