# PC forms, wave 23: vehicles (#2528-#2533, #2539)

## Done

Checked the PC build's forms in seven issues against Android's binary and DWARF; all adopted with both builds
identical (`make`, `make ARCH=arm64`) and `tools/dwcmp.py -a --types --inlined --scopes` no worse:

- `CCarCtrl::FlyAIPlaneInCertainDirection` (#2528): `Yaw`/`Turn` negated, then multiplied by a `*=` on a line of their
  own; the constant first in each MIN/MAX; `CMaths::Max(1.0f, CTimer::GetTimeStep())`. dwcmp's inlined Max (`v1`
  `=1f` in the original, `d2` in ours) is gone; our rows land at the original's lines and columns.
- `CCarCtrl::FlyAIHeliInCertainDirection` (#2529): `CVector MoveVec = pHeli->m_vecMoveSpeed; MoveVec.z = 0.0f;`, one
  row at the original's column.
- `CAutomobile::ProcessControl` (#2530): the wheel count's MAX macro; the steer limit's Min on its own line, then
  `ASin(...) / DEGTORAD(pHandling->fSteeringLock)`. Beyond the issue: the original's line 5622 has the handling
  pointer's load, the steering lock's load, the multiply by PI and the divide by 180 all at column 59 and the outer
  divide at 58, which is a macro's expansion (`/DEGTORAD(`); a `DEGTORAD` is now defined above ProcessControl (name
  unconfirmed). `fSteerLimitNotSkid`'s location list moved closer to the original's.
- `CWaterLevel::CalculateWavesForCoordinate` (#2531): PC's single statement with the MAX macro costs Android 12 bytes
  (the select sinks below the multiply-add: `vcmpe`/`it gt` instead of `vmax`) in either argument order. The
  original's rows have the `vmax` at 2609:20 and the scale and add at 2621 (columns 34 `*`, 26 `+`, 18 `=`), after
  `Shad1`/`Shad2`'s declarations (2614-2615): `*pResultShading = MAX(0.0f, Dot...);` then
  `*pResultShading = 0.27f + 0.65f * *pResultShading;`, which matches on both builds in either MAX order (PC's kept).
- `CTrain::ProcessControl` (#2532): `static float DerailSpeed = 1.0f;` (`> DerailSpeed * 0.95f`, `> DerailSpeed`) and
  `static float BendyLimit = 0.996f;`: dwcmp's scope and location-list differences for both are gone.
- `CHeli::GenerateHeli` (#2533): `Coors.z += 200.0f;` then the Max.
- `CQuadBike::ProcessControl` (#2539): `MIN(0.07f, ...)`: same bytes and rows.

## Learned

- A never-written `static float` folds away on Android (no data, no location), so the PC build's data is the only
  place its value shows.
- A degrees-to-radians macro shows in the line table as several operations (a load, the multiply, the divide) on one
  column with the enclosing operator just before it.
- The MAX macro in a larger expression can sink the multiply-add into both arms of the select; the original's
  `vmax` there came from MAX being a statement of its own.

## Next

- `CAutomobile`'s other `* PI / 180.0f` (`SetSteerAngle(fSteer * (pHandling->fSteeringLock * PI / 180.0f))`) may be the same macro; unchecked.
