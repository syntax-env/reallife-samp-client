# EventHandler.cpp, the structure and intent read (#1584)

## Done

- Read all of `src/Code/EventHandler/EventHandler.cpp`, starting from `tools/dwcmp.py -a --loclists --inlined --scopes
  --types`: 35 functions with differences down to 12 on each of armv7 and arm64, bytes unchanged.
  - Early returns, not nested `if`s, in `ComputeChatPartnerResponse`, `SexyPed`, `SeenCop`, `Danger`, `PedSoundQuiet`,
    `GotKnockedOverByCar`, `SeenPanickedPed`, `PotentialWalkIntoFire`, `DeadPed`, `PedThreat` and the passive vehicle
    collision: the locals are at function scope in the DWARF, and the declaration lines leave room for
    `if (...) { return; }` and a blank line.
  - `const` event pointers, as the DWARF has them, in seven responses; `numLoops` an `int32`.
  - No locals in `ComputePassObjectResponse`, `SignalAtPed`, `InteriorUseInfo`: the fields go through a cast of `pEvent`
    (this also fixed the inlined copies' `pEvent` locations in `ComputeEventResponseTask`).
  - Declaration order in `ComputeObjectCollisionResponse`, `ComputeAttractorResponse` (the old comment had read the
    DWARF's listing order, the declaration lines say `pEffect` first), `pVehicle` outside the test in
    `ComputeCarUpsideDownResponse`, the `pTaskFollowLeader` local.
  - Values: `sameGang = true` first in its block, `bAddEventDraggedOutCar = false` before `SetIsStanding`,
    `bBeingKilledByStealth = !...`, `bAlreadyReacting` set in an `if`, `doResponse = a || b || c`, and `bFlee = ...`
    (one expression over the lines 6321-6324, `GetWeaponUsed` inlined at 6324, `if (bFlee)` at 6327).
  - `vecNorm = -1.0f * forward`: the original multiplies, there's no unary minus.
  - `HandleEvents` reads `pPedIntelligence->m_taskManager` (no inlined `GetTaskManager`), with `CEventHandler` a friend.
  - `TaskSeekEntity.h`: the template's `seektype`, `entType`, `slot`, `bAbort` (first `Serialize`, `MakeAbortable`).
- Comments on what the response functions do, at the file's density, and three `// original bug:` marks:
  `pDraggingPed` NULL in the dragged-out response's branch that reads it, `pInflictorPed` NULL in the gas test, fleeing
  a NULL `m_pMyVehicle` (shot fired, vehicle on fire).

## Learned

- In a response of this shape, a local at function scope that the code only uses after a NULL test means an early
  return, and the gap in the declaration lines (four lines and a blank) confirms it.
- `= const 0` on a bool with a whole condition behind it: `bool b = false;` then `b = x || y;`. JumpThreading drops the
  assignment's dbg.value. `if (cond) b = true;` gives `=0 =1` instead, which is what `bAlreadyReacting` wanted.
- Where a value's dbg.value lands matters: `=0 =1` against `const=0` was `sameGang = true` being the last statement of
  its block; moving it first keeps a range.
- `tools/cuenums.py` lists `CTask`'s anonymous abort enum as only in the original, but ours has it: the key differs.

## Left

- `ComputeDamageResponse`: the DWARF has a second `pNewAnim` with no location, in a block around `BlendAnimation` alone
  (line 3855). A real shadow leaves the outer one unset and moves the block, so bytes change: **unconfirmed** what it
  was. Noted in the code.
- `ComputeVehicleDamageResponse`'s `pEventVD` has no location in the original (nor have the inlined `this`es), `r1/r6`
  in ours. `ComputeDeadPedResponse`'s `fRangeSqr` is `d0` in the original, a constant in ours. `HandleEvents`'
  `pNonTempTaskEventResponse` has no location in ours. `ComputeEventResponseTask`'s inlined attractor copy keeps `pEvent`
  in `r5` in the original (the two labels sharing a body may be why).
- `CMentalState::IncrementAnger`'s extra `CTaskTimer::IsSet`, and the seek task's `ControlSubTask` missing one
  (headers); `GetIsTypePed` for `GetType` in two `Serialize`s; the `eCEntitySeekPosCalculator` enum's use isn't found.
