# 2026-10-28: TaskCarAccessories.cpp, second pass (chunk #168)

## Done

- `wip/Code/Task/TaskCarAccessories.cpp` now has 363 matching functions, up from 320 (about 32 KB of the unit's
  34 KB as counted by funcdiff). Two functions aren't written yet:
  `CTaskSimpleCarSetPedInAsDriver::ProcessPed` and `CTaskComplexGoToCarDoorAndStandStill::ControlSubTask`.
  Seven functions are written but don't match yet; the draft's first comment lists them with what differs.
- Header changes:
  - `src/Code/Task/TaskJumpFall.h` declares `CTaskComplexGetUpAndStandStill`, copied from the DWARF
    (`CTaskComplexCarSlowBeDraggedOutAndStandUp` creates one).
  - `TaskGoTo.h`:
    - `CTaskSimpleGoToPoint::WasTaskSuccessful` is now inline (DWARF: TaskGoTo.h:145).
    - `CTaskComplexGoToPointAndStandStill::SetTarget` now tests `m_vTarget != vTarget`. The DWARF's copies inline
      `operator!=`, which inlines `operator==`.
  - `TaskCarUtils.h`: `CTaskUtilityLineUpPedWithCar::SetPedAndCarLinkState` (DWARF: TaskCarUtils.h:152, it sets
    `m_nZFlag`) and `GetZFlag` are now inline. The body of `GetZFlag` is **unconfirmed**: none of its copies were
    checked.
- `make` stays identical, wipcheck shows 43 gained and no losses, the header check passes, and vtables match
  (42/42 across `TaskCarAccessories.h` and `TaskJumpFall.h`).

## Learned

- In `CTaskSimpleCarSetPedSlowDraggedOut::ProcessPed`, the passenger loop runs to `m_nMaxPassengers` (0x48c), not
  `m_nNumPassengers`.
- Store order told which way assignment chains run:
  - `PositionPedOutOfCollision` stores the current heading first:
    `m_fCurrentHeading = m_fDesiredHeading = h`.
  - `CTaskSimpleCarJumpOut::ProcessPed` assigns `m_fDesiredHeading` in its branches, then copies it to the current
    heading.
  - `CTaskSimpleCarSetPedOut::ProcessPed` calls `SetUsesCollision(true)` before it clears `bInVehicle` (§4.3).
- Operand order in conditions:
  - `m_iTargetDoor == CAR_DOOR_RF && AnimGroup == 16` loads the door before the test, as the original does; the
    reverse order loads it conditionally.
  - `PositionPedOutOfCollision` always calls `GetIsLineOfSightClear`. The original stores the result into
    `bPositionPed` before testing it; it doesn't use `||`.
- `CTaskSimpleCreateCarAndGetIn` searches for its node with a cut-off of `999999.9f` (0x497423fe), not `999999.0f`.
- `ProcessPed` of SlowDragPedOut and BikeJacked inline `SayJacked` and `SayJacking`; both need prototypes at the top
  of the file.
- My bit-index count over `CPedFlags` was right for bits up to word 2, but wrong where the original's `ldm`/`stm`
  copies the flag words: the register that changes tells which word holds the bit. JumpOut's flag is `bFallenDown`
  (0x48c bit 20), not the bit 52 I counted.

## Next

- `CTaskSimpleCarSetPedInAsDriver::ProcessPed`: about 956 bytes, close in shape to the passenger version, which
  matches.
- `CTaskComplexGoToCarDoorAndStandStill::ControlSubTask` (1028 bytes).
- The seven near-misses in the draft's first comment. `CreateFirstSubTask` needs the original's return structure:
  which `CreateSubTask` calls were merged into a shared tail call before inlining.
