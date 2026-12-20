# 2026-11-30: #2815, the original's names in Code/Peds and Code/Vehicles

## Done

- PedIK: the eighteen `TweakFloat`s the original declares at PedIK.cpp:361-364 and 409-426 (`ROTATE_TORSO_FOR_ARM_*`,
  `IK_APPLY_SLOPE_*`, `IK_APPLY_*_ROLL_LIMIT`, `IK_WAIST_HEIGHT`, `IK_ANKLE_HEIGHT`, `IK_APPLY_ROT_*_MULT`), placed by
  value and by which bone each multiplier rotates; the roll limits' negative bounds are `-LIMIT` (one constant each
  in the DWARF). Our invented `PED_FRAME_*` enum became `#define`s, removing PedIK's "only in ours".
- Population: `POP_WORLD_ZONE_*`, `CScriptsForBrains::PED_STREAMED`, `DECISION_MAKER_PED_INDOORS`, the kill task's
  `NO_DUCKING`/`COMPETENCE_GOOD`, `STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD` for the requests' `10`. PopCycle:
  `RACE_UNKNOWN`, `POP_WORLD_ZONE_DEFAULT`/`POP_WORLD_ZONES`. CopPed: `DECISION_MAKER_PED_INDOORS`/`_COP`.
  PedTaskRecord: the `*_STAGE` values and `MAX_NUM_SCRIPTED_TASKS`.
- Bike and Trailer: `G_fGravity` and `nNumWheels` in the adhesion (`(0.02f / 5.0f) * ... * 0.25f` is
  `G_fGravity * ... / nNumWheels`: the same constant, and the divide by 4 folds to the multiply), Trailer's
  `BILLS_EXTENSION_LIMIT`. VehicleAnimGroupData: `GET_IN`... for `m_criticalBlendTimes`' indices, and the header's
  copy loops bound by `MAX_INOUT`/`MAX_DOOR_TIMES`.

## Learned

- Typed enums the original's units list (`eMoveState`, `eWantedLevel`, `eCrimeType`, `AssocGroupId`...) mean a
  variable or parameter declared with that type, not a literal: left, as changing a declaration's type is more
  than naming.
- QuadBike's, DamageMgr's, door's and Automobile's tweak floats are already declared, their uses unconfirmed by
  earlier sessions; left.

## Next

- `#define`s for the remaining literals in the three directories.
