# Code/Task TaskTypes and TaskThreatResponse from source

## Done

- `src/Code/Task/TaskTypes.cpp`: all 4 functions match.
- `src/Code/Task/TaskThreatResponse.cpp`: 65 of 66 functions match;
  `CTaskComplexExtinguishFires::ControlSubTask` (same size) is in `config/nonmatching.csv`.
- `wip/Code/Task/TaskSeekEntity.cpp`: 67 of 72 functions match. Its first comment lists what's left: the
  `CFollowLeaderOffSets` constructor (and the static initialiser that inlines it), and two
  `CTaskComplexFollowPedFootsteps` functions.
- Headers: `TaskThreatResponse.h` and a partial `TaskFlee.h`. `TaskSeekEntity.h` now has the
  `CFollowLeaderOffSets`, `CTaskComplexSeekEntityAnyMeans<T>`, `CTaskComplexSeekEntityAiming` and
  `CTaskComplexFollowPedFootsteps` inline members. Also added: `CPointRoute`'s inline members (`Route.h`), the
  `CTaskSimpleCower`/`CTaskSimpleHandsUp` macro members (`TaskAnims.h`), and `CTaskSimplePause` (`TaskBasic.h`).
  `TaskCar.h` gets the inline `CTaskComplexLeaveAnyCar`/`CTaskSimpleCarDriveTimed` constructors and
  `CTaskComplexDriveToPoint::SetTarget`; `TaskGoTo.h` gets `CTaskComplexGoToPointAndStandStill::SetTarget` and
  `CTaskSimpleGoTo::SetMoveState`; `TaskGangs.h` gets `CTaskComplexSignalAtPed`.
- `CTaskTimer::IsOutOfTime` was missing its `m_bIsActive` test (`TaskTimer.h:53` in the original): an inactive timer
  is never out of time. Every unit that already used it still matches.

## Learned

- Two case values one bit apart fold into an `orr` and one compare unless the cases have their own bodies
  (`docs/symptoms/switch-cases-one-bit-apart-orr.md`).
- An index switch with a case equal to its default becomes selects unless each switch has an explicit
  `default:` (`docs/symptoms/index-switch-explicit-default.md`).
- Every member of `CTaskSimpleCower` and `CTaskSimpleHandsUp` sits on one header line (a macro), so each user emits
  their vtables and weak `Clone`/`Serialize`. Their string uses keep "Cower" and "HandsUp" out of the literal pool
  (extended `docs/symptoms/string-address-adr-vs-rodata.md`).
- In a switch lowered to compares, the literal pool runs from the last case to the first (extended
  `docs/symptoms/switch-case-order-sets-literal-pool.md`).
- `CTaskComplexFollowLeaderAnyMeans::CreateSubTask` calls `SetMaximumMoveState` on a `CTaskComplexSeekEntityAnyMeans`
  through a `CTaskComplexSeekEntity` cast, writing past the object (+0x50 in a 0x34-byte task). The original does
  this, so the source keeps the cast.
- `CTaskComplexGoToPointAndStandStill::SetTarget` is inlined in InvestigateDeadPed and ExtinguishFires. The
  original if-converts the z compare in the first and nothing in the second. A grid of 36 condition forms (`==`/`!=`
  chains, `bool` temporaries, nested ifs) matches one caller or the other, never both.

## Next

- `wip/Code/Task/TaskSeekEntity.cpp` (the rest of chunk #181).
- Other unclaimed chunks: #171, #158, #156.
