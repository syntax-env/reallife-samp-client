# Weapons, SaveLoad and Vehicles: intent reads with each unit's enum list (intent wave 15)

## Done

- #2192: `BulletInfo.cpp`, `Explosion.cpp`, `ProjectileInfo.cpp`, `ShotInfo.cpp` and `GenericGameStorage_overlap.cpp`
  read line by line (#1665, #1621). Names the original's compile units show, `Object.h`'s `OB_COL_*` (the DWARF's
  anonymous enum), comments and `// original bug:` notes (the slot searches that read one past a full table, a
  shadowed loop counter). `CShotInfo::GetPositionOfPossibleFlame` takes the line table's two ifs and loses the
  `bResult` local the DWARF doesn't have.
- This pull request: `Heli.cpp` (read to `InitHelis`, the rest scanned), `MonsterTruck.cpp` (scanned),
  `Transmission.cpp`'s file-scope `CHANGE_DOWN_RATIO`/`CHANGE_UP_RATIO`, `WaterCreatures.cpp`'s `GAME_OBJECT`
  (#1656, #1662).

## Learned

- **Our own names written as enums add DWARF the original lacks.** `door.h`'s `DOOR_AXIS_*`/`DOOR_DIRN_*`/
  `DOOR_FLAG_*`/`DOOR_STATE_*` and `windmodifiers.h`'s `WINDMODIFIER_HELI` are names of ours (none in the DWARF), so
  every unit that used them gained an anonymous enum no original unit has (`Heli.cpp`'s list showed three). They
  are defines now; a name of ours for a value the DWARF doesn't name should be a define from the start.
- The enum-list oracle also finds file-scope constants: `Transmission.cpp`'s ratios (`DW_TAG_variable` with
  `DW_AT_const_value` at the CU's top level), and `door.cpp`'s original lists fifteen `DOOR_*` rate and speed
  constants (`DOOR_DAMP_RATE`, `DOOR_SLAM_SHUT_SPEED`, `DOOR_SPEED_MIN_LIMIT_TRAIN`...) our source spells as
  numbers or statics: a naming lead for `door.cpp`.
- `pHandling->mFlags` is the model flags (`VehModelFlags`, `MF_*`): `0x2000000` there is `MF_IS_HELI`, not
  `HF_LOW_RIDER`.

## Next

- `Heli.cpp`'s frame ids (`m_aCarNodes[12..15]`, `UpdateWheelMatrix(4/7/2/5)`) once #2175's heli frame names are on
  main (the original's unit has the frame enum); `NO_CAR_LIGHT_OVERRIDE` likewise. `Transmission.h`'s `MAX_GEARS`
  (a `const uint8` 6, used in an expression in `Transmission.cpp`; where isn't known).
- `MonsterTruck.cpp` and `Heli.cpp` from `InitHelis` on: a full line-by-line read.
