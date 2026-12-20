# 2026-11-30: #2815, the original's names in Code/Task (and PedGeometryAnalyser)

## Done

- Went through `tools/cuenums.py`'s "only in the original" lists for every unit under `src/Code/Task/` and used the
  original's names where ours wrote numbers: TaskSecondary's eleven `TweakFloat`s (`DEFAULT_PICKUP_*`,
  `DEFAULT_PUTDOWN_*`, `DUCK_MIN_MOVE_SPEED`) and `CTaskSimpleFacial::FACIAL_*`; TaskCarAccessories'
  `PLANE_ROLLOUT_TIME`, `CAutoPilot::MISSION_*`, `TICKET_SINGLE`, the `CTaskSimpleCarWaitToSlowDown` modes,
  `CVehicleAnimGroup::DOOR_TIME_*`/`ANIM_OFFSET_*`, `NO_CAR_LIGHT_OVERRIDE`, `PEDIK_SLOPE_PITCH` and
  `AE_VEHICLE_AUDIO_TYPE_*` (in place of `AE_CAR`/`AE_BIKE`, which the original's unit doesn't have); cover's
  `CCoverPoint::COVTYPE_*` (replacing our invented global `eCoverPointType`), `COVUSE_LOWCOVER` and
  `CCover::NUM_COVERPOINTS`; `CTaskCategories::TASK_CATEGORY_*` and `MAX_PLAYER_RELATIONSHIPS`;
  `CTaskComplexDriveToPoint::MODE_*`; formation's `MAX_NUM_PEDS`/`MAX_NUM_POINTS`; `CPedGroupMembership::LEADER`/
  `MAX_NUM_MEMBERS` and the kill task's `NO_DUCKING`/`COMPETENCE_*` in taskallocator; `CPedGeometryAnalyser`'s
  hit sides (`FRONT`...) and `DIR_*` plus the file-scope `ms_EntityIsTall`.
- `STATUS_PLAYER_DISABLED` for the `SetStatus(9)` calls (TaskPolice, TaskCarAccessories): the status enum has had
  that name since; the old "9 isn't named" comment was stale.

## Learned

- Adding the original's anonymous enums to headers is safe: clang 5 emits an enum only into units that use it, so
  `cuenums --brief` over the whole tree only moved "only in the original" counts down.
- TaskPlayer's `SURFACE_DIVE_ANGLE_MULT`/`SWIM_PITCHROLL_SCALE_MAX`, TaskAttack's local `HIT_*` enum, TaskBasic's
  `MODE_USE_PARTNER_ONCE`, TaskSeekEntity's `MODE_*` and the `ABA_FLAG_*` enum (ours spells them `ASSOC_*`, in
  Animation's header) are left: no use found that the bytes can confirm, or the header is outside Task.

## Next

- `#define`s for the remaining magic numbers in Task, Vehicles and Peds, and the Peds/Vehicles DWARF names.
