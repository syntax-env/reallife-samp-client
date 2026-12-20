# carctrl.cpp and script.cpp: names from the units' enum lists (intent wave 15)

## Done

- `carctrl.cpp` (#1551): the autopilot's missions, temporary actions and driving modes by name (switch labels on
  `AutoPilot.Mission`/`TempAction`/`DrivingMode` too: the unit's DWARF carries all three enums, so the original named
  them in expressions; a source naming the field's values there and numbering its case labels is implausible),
  vehicle creators, `STATUS_GHOST`, `LOOKING_BEHIND`, `DT_WHEEL_INTACT`, wheel indices, `SELECTEDWEAPON_*` (the
  planes' and helis' `m_SelectedWeapon`; `eOrdnanceType`, which we had there, isn't in the original's CU),
  `PEDMOVE_SPRINT`, `CONTEXT_GLOBAL_CAR_POLICE_PURSUIT`, wanted levels, `POPCYCLE_TYPEGROUPS + Gang` for the gangs' car
  groups, `STRFLAG_FORCE_LOAD`, `CAutoPilot::CAR_NUM_PATHNODES_LOOKAHEAD` for `DoPathSearch`'s node count. Where
  `dwcmp --inlined` listed `CMaths::Min`/`Max`/`Abs`/`ASin` calls the original doesn't inline, they're the `MIN`/`MAX`/
  `ABS` macros and `asinf` now (same bytes on both builds), and `60.0f * Forward` is the original's `operator*`.
- `script.cpp` (#1563): the script argument types `ARGLIST_*` (`commands.h:3386`, added to `commands.h`), autopilot
  missions, `AREA_MAIN_MAP`, `CDecisionMakerTypes::DEFAULT_DECISION_MAKER`, `CCamera::FADE_IN`, vehicle/char/object
  creators (`MISSION_BRAIN_OBJECT`), `FO_FONT_STYLE_STANDARD`, `CEventTypes::EVENT_NONE`, `STRFLAG_*`,
  `CTaskSequences::MAX_NUM_SEQUENCE_TASKS` (added to `TaskBasic.h`).
- `autopilot.h`: the driving modes are the DWARF's (an anonymous enum in `CAutoPilot`, AutoPilot.h:30; the comment
  said they weren't), and the last one is `DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS`. The original nests the
  `MISSION_*`, `TEMPACT_*` and `DRIVINGMODE_*` enums in `CAutoPilot`; ours stay at file scope (moving them would
  qualify every use in ~30 files).

## Left

- Waiting for open pull requests that add the names: `script.cpp`'s `PlayerState` values (#2165 nests
  `PLAYERSTATE_*` in `CPlayerInfo`), `SearchLightState = 0` (`SEARCHLIGHT_*`, #2163), `nSwirl = 3` (`SWIRLS_*`,
  #2117), `CGameLogic::GameState != 1 && != 2` (#2125), `m_BigMessage[1]` (#2117), `SetDefaultTaskAllocatorType(1)`
  (`DEFAULT_TASK_ALLOCATOR_*`, #2179 or #2163), `PED_STREAMED` (#2163).
- Both units' CUs still lack `FRUSTUM_LEFT` (no literal found; perhaps an inline of `Camera.h`), `script.cpp` also
  `DECISION_MAKER_PED_GROUPMEMBER`, `MAX_NUM_DECISIONS` (likely `PedIntelligence.h`'s inline `CDecisionMaker`
  loops, which spell 41), `ePedPieceTypes` and `eWeaponState`, and `STRINFO_*` (the `Streaming.h` rename).
- `carctrl.cpp`'s `CarRating` values (0, 5, 13 cops, 14 + gang, 24 police boat, 25 dealers) have no enum in the
  DWARF; they stay numbers. `JoinCarWithRoadSystem` inlines a `CMaths::Sqrt` where we call `Magnitude2D`, and
  `FlyAIHeliInCertainDirection` a `GetMoveSpeed` we don't place: not found yet.
