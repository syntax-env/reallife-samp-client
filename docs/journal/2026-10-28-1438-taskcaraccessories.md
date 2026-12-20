# 2026-10-28: TaskCarAccessories.cpp drafted (chunk #168)

## Done

- `src/Code/Task/TaskCarAccessories.h` now has all 32 classes from the DWARF. Changes:
  - Every constructor is public (other units construct these tasks).
  - Added in-class bodies for every weak `Clone` and `GetTaskType`, for the `MakeAbortable`s that return a
    constant, and for the accessors the DWARF has inline.
  - `CTaskComplexGoToCarDoorAndStandStill::Serialize` (weak) is written. It saves the vehicle slot, move state,
    driver flag, seat, radius, slow-down distance and seek time, but not `m_fMaxSeekDistance`.
  - `CTaskSimpleCarSlowBeDraggedOut::Clone` passes `false`, not `m_bDraggedBySelf`; the original stores a zero
    there.
  - `CTaskSimpleCarWaitForDoorNotToBeInUse` befriends `CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse`, whose
    `ComputeTarget` and `Clone` read `m_iTargetDoor` directly: `GetTargetDoor` is declared, but no inlined copy
    exists.
  - The header check and `tools/vtables.py` pass (31/31).
- `wip/Code/Task/TaskCarAccessories.cpp`: 320 of the unit's functions match (about 20.5 KB). Its first comment
  lists what's left: 44 functions, about 14.9 KB, mostly big `ProcessPed`s and the complex tasks' sub-task
  functions. One function is written but doesn't match: `CTaskSimpleSetPedAsAutoDriver::ProcessPed`. The original
  reads and writes the first two words of `m_nVehicleFlags` together when it sets `bEngineOn` from `bEngineBroken`.
  Three spellings of that line didn't change it.
- Header helpers other units can use:
  - `CVehicleAnimGroup` and `CVehicleAnimGroupData` have `ComputeProcessDoorTimes`, `DoCloseDoorAfterGettingOut`,
    `DoCloseDoorAfterGettingIn` and `DoOpenDoorBeforeGettingIn`. The flag polarity is **unconfirmed**: the code only
    shows which bit each one tests.
  - `CTaskSimpleGoTo::GetMoveState` is inline (TaskGoTo.h:86 in the DWARF).
  - `operator!=(CVector, CVector)` is now `!(a == b)`. The DWARF's copies inline `operator==`, and
    `SetTarget`'s copies only matched that way. `make` stays identical and wipcheck shows no losses.

## Learned

- Inlined door switches whose result is an uninitialised local only match with `CAR_DOOR_LF` as the first case. The
  out-of-line copy of each switch matches in any order. Details are in
  `docs/symptoms/uninitialised-switch-result-case-order.md`.
- `CTaskSimpleCarGetIn::ProcessPed` tests the anim id with an `==` chain. A range test loads the `int16` unsigned
  (§4.7).
- `CTaskSimpleCarCloseDoorFromOutside::StartAnim` picks the pad with a `switch (pPed->GetPedType())`, not an
  if/else.
- `CTaskComplexCarSlowBeDraggedOut::CreateTaskUtilityLineUpPedWithCar` uses the DWARF's locals `iBlendTime` and
  `vInitialBlendVector`. These are in the DWARF, so this isn't a FAKEMATCH.

## Next

- The rest of the unit, starting with the medium-sized functions: GetOut's `ComputeAnimID` and `StartAnim`,
  SlowDragPedOut and SlowBeDraggedOut, the GoToBoatSteeringWheel sub-tasks, and `SayJacking`. Then the big
  `ProcessPed`s and `CTaskComplexGoToCarDoorAndStandStill`'s sub-task functions.
