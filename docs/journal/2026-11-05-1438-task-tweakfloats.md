# TaskJumpFall, TaskPlayer, TaskCar: the DWARF's tweak floats and enums (intent wave 15)

## Done

- Named what each unit's compile unit says the original spelled by name (#1643, #1645, #1635, part of #1622):
  `TaskJumpFall.cpp`'s and `TaskPlayer.cpp`'s `TweakFloat` constants (`IN_AIR_PRETEND_GRAB_UP_FORCE`, `CLIMB_VAULT_*`,
  `JETPACK_*`, the swim task's `SWIM_*` and `SURFACE_*`), `PlayerControlFighter`'s `FIGHTER_*_BREAKFIGHT_*`, the
  landing tests' `landingTime`, `CTaskComplexJump`'s `CLIMB_*`, `CPedStuckChecker`'s `PED_*STUCK*`, `CPedIK`'s
  `PEDIK_*` (now in `PedIK.h`, replacing `PedIK.cpp`'s and `Ped.cpp`'s guessed names), `ABA_FLAG_*` instead of the
  `ASSOC_*` macros, `STRFLAG_*`, `LOOKING_FORWARD`, `AREA_MAIN_MAP`, `PED_*` frames, and in `TaskCar.cpp` the
  autopilot missions, `TEMPACT_NONE`, door states, `eMovementChoices` and `CTaskSimpleCarWaitToSlowDown`'s slow types.

## Learned

- **File-scope `DW_TAG_variable`s with `DW_AT_const_value` are named constants the source still spells as numbers.**
  The tweak floats (`typedef const float TweakFloat`) of a unit are in its compile unit only if the code uses them
  (clang emits the global only when it's referenced; GlobalOpt turns it into a constant value), so each one has a use
  to find. Their declaration lines sit just before the function that uses them, in use order.
- **The line table's columns tell which operand is the constant.** `m_fRollAngle += SWIM_ROLL_RATE*vec2DStickVector.x*
  CTimer::GetTimeStep();` puts its two `vmul`s at columns 35 and 54: 14 characters before the first `*` (the
  constant's name), 18 between them (`vec2DStickVector.x`). Lengths of candidate names against the gaps settle which
  constant a line used and in which order; constant folding makes the bytes the same either way.
- A float constant compared with an integer (`m_nFightIdleMoveCount >= FIGHTER_NOLOCK_BREAKFIGHT_COUNTER`, 2000.0f)
  still compiles to the integer compare: InstCombine folds `uitofp x >= C` back to an integer compare when `C` is
  small enough to be exact.

## Next

- `Ped.h`'s `PED_*` frame enum is part of `HierarchyIds.h`'s one anonymous enum in the DWARF (after the vehicles'
  groups, `PED_NULL = 0`): move it there once #2175 (which extends that enum) is merged. Until then units using the
  `PED_*` names carry an enum keyed `PED_NULL` where the original's is keyed `CAR_NULL`.
- `Ped.cpp`'s tweak floats (`FALL_HURT_*`, `PED_SLOPE_*`, `PED_HEADING_RATE_ACCEL_*`, `PED_MAXFALLINGSPEEDCHANGE`,
  `BIKE_RIDING_SKILL_LIMIT`) and its enums (`MIRTYPE_*`, `KNOCKOFFBIKE_*`, `DEFAULT_DECISION_MAKER`...), the same way.
- `TaskJumpFall.cpp`'s `IN_AIR_PUSH_FRAC` and `IN_AIR_FALLTODEATH_ANIMSTART_VEL`, `TaskPlayer.cpp`'s
  `SURFACE_DIVE_ANGLE_MULT` and `SWIM_PITCHROLL_SCALE_MAX`: in the DWARF, their uses not found yet.
