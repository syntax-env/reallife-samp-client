# PC forms, wave 20: Camera.cpp, bameshop's SortPolygons, bamatrix's MatrixOrthoNormalize (#2443, #2445)

## Done

Every item of #2443 and #2445 tried in Android's source and decided on Android's binary (both builds identical,
`dwcmp -a --types --inlined --scopes --loclists`, `lines.py --cols`, `cuenums.py` before and after):

- **Constants** (`AIMWEAPON_SETTINGS`' 35/70, `PEDCAM_SET`'s 45/85 (and its 45s), `TryToStartNewCamMode`'s heli 60, 190,
  145, 28): adopted as `DEGTORAD(N)`. Android's bytes are the macro's: clang folds `N * PI / 180.0f` in single
  precision (0x3f1c61ab, 0x3f9c61ab, 0x40543b68, 0x3efa35de, 0x3fbde44e... are exactly the decimal literals' bytes);
  PC's one-ulp-lower data is the same expression folded in double by cl. Code, data and DWARF unchanged.
- **WaveFunc** `DEGTORAD(tBig)`: adopted; same bytes, and the line table gets better: the original has the `* PI` and
  `/ 180.0f` on one row and column (the macro's), the written-out form had two columns.
- **Process_Cam_TwoPlayer** case 1's `CamTargetEntity = Players[0].pPed` in each arm: adopted; the original's
  tail-merged store has a line-0 row for its address load (two source lines merged), which only the two-copies form
  gives. `< 21`, `< 6`, `MIN(1.0f, x)`: adopted (same bytes and DWARF).
- **Process_Cam_TwoPlayer_InCarAndShooting**'s `CWorld::Players[0].pPed->m_pMyVehicle->GetPosition()`: adopted (same
  bytes and DWARF; the reload is CSE'd on Android).
- **Process_M16_1stPerson**: the step in `fSoftMoveRate` (`*=`) adopted, and not just for the heading: Android's
  location lists (`fSoftMoveRate` d4/d13/d2/d13/d0/d2/d3/d2/d0/d3/d0, `fSoftLimitAngle` d3/d1) say the two alpha
  limits keep their step in `fSoftMoveRate` too, which needs the second `fSoftMoveRate = ...` PC has before the
  MaxRotationDown limit; both lists now match the original exactly (they were the other way round). The bike branch's
  chains (`DistBack = HeightToNose = 0.0f;` before `GetBonePosition`, `MaxRotationDown = MaxRotationUp = ...` after):
  adopted; `HeightToNose`'s and `DistBack`'s zero now starts at the original's address (+0xf12, was +0xf2c).
- **SortPolygons** (bameshop): the pixel-format test as an if chain, adopted as one macro, `RASTERHASALPHA` (name
  unconfirmed): the original has the format load, mask and first compare on one row and column (261:21, then 0:21),
  which a switch (compares at the `switch`'s column) or a written-out chain (at the `||`'s) doesn't give; the macro
  does, and PC's evidence (the format read for each compare) makes it an if chain.
- **MatrixOrthoNormalize** (bamatrix): the reciprocal lengths and dot products in `vInner` and `vOuter`, adopted, and
  Android's location lists tell which is which (PC can't): `vInner` holds the reciprocal lengths (d15, {d15,d14},
  {d15,d14,d3}), `vOuter` the absolute dot products. Both lists now match the original's exactly.
- Kept Android's form, with a line for the PC port: **Process_Editor**'s `TargetCoors` (the original's DWARF has the
  inlined `CVector::operator+=`, line 5297; PC's three member assignments drop it) and its `DEGTORAD(YValues) / 50.0f`
  (12 bytes longer on Android: `vmul` by PI and `vdiv` by 180 where Android multiplies by the folded 0.017453292f);
  **Process_FollowCar_SA**'s clamp (the original's DWARF has an inlined `CMaths::Min` at line 4330; `MIN` drops it).

## Learned

- A one-ulp difference between Android's and PC's data for an angle is `DEGTORAD(N)`: clang folds in float, cl in
  double. Compute both before deciding (Python's `struct` rounding both ways).
- Location lists decide which local or member holds a value when the code can't: two vectors the source never reads
  (`vInner`, `vOuter`), or a step kept in one of two floats (`fSoftMoveRate`/`fSoftLimitAngle`).
- An expression whose loads and compares all share one row and column is a macro expansion
  (`docs/symptoms/one-row-for-a-compare-chain-is-a-macro.md`).

## Decided

- PC's draft forms go further on Android where Android's DWARF says so (M16's alpha limits, `vInner`/`vOuter`'s
  roles); worth passing back to the PC side.

## Next

- The PC side can take: `vInner` = reciprocal lengths, `vOuter` = dot products; M16's alpha limits use
  `fSoftMoveRate` too; SortPolygons' chain as a macro.
