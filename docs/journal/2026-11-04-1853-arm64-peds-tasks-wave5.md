# arm64 for Peds and Tasks, wave 5 (EventHandler, TaskCar, TaskGoTo, TaskPlayer)

## Done

Code shapes from the arm64 line table (columns, statement order) and DWARF (inlined calls, locals), each checked on
both architectures (armv7 `make` identical, every changed function still matching on armv7).

- **Now link on arm64** (rows dropped from `config/nonmatching-arm64.csv`): `TaskPlayer.o` (30/39 to 39/39) and
  `TaskCar.o` (every function it keeps; the three `XX` left are COMDAT copies kept from other objects).
- TaskPlayer: `CTaskSimplePlayerOnFoot`'s constructor initialises `m_nPlayerIdlesAnimBlock` and `m_fControlSprint` in
  the initialiser list (column 1 rows on lines 63/64, before the body's `{` at 65); `ProcessControlAI`'s heading is
  `ATan2(-(m_vecTargetPos - pos).x, (m_vecTargetPos - pos).y)` (the DWARF's inlined `operator-`), plus its
  `GetIsStanding()` and `CVector2D::operator*=`; `PlayerControlFighter` clamps `moveBlendRatio` with `MIN` before
  `fStickAngle` (line 1078, no inlined `CMaths::Min`); `ProcessSwimmingResistance`'s idle height uses `MAX` and
  `fReqZSpeed -= m_vecMoveSpeed.z` is its own statement (line 2750, column 15), then the clamp, then `+=`;
  `ProcessControlInput`'s torso pitch is `vec2DStickVector.x * -0.08f * MAX(...)` (register order of the two `cset`s);
  `ProcessSwimAnims` nests the dive test (`if (pAnim) { if (...) } else`, column 9); `ProcessEffects` adds 180 to
  `angle` in a statement of its own (line 2864).
- TaskCar: `CTaskComplexLeaveCarAndWander::CreateNextSubTask` uses `GetTaskDefault`/`AddTaskDefault` (the DWARF's
  inlined calls); `CTaskComplexScreamInCarThenLeave::CreateSubTask` tests `> 512` for the `false` task first (line
  6194 is `false`, 6198 `true`); `CTaskComplexLeaveCar::CreateNextSubTask`'s `nStatus` includes the `+ 1` (column 94
  on line 5181); `ProcessArmBopping`'s second random test is `!(... < 996)`
  (`docs/symptoms/arm64-negated-compare-keeps-its-constant.md`); `CTaskComplexDriveToPoint::Drive` initialises
  `pReturnTask = m_pSubTask` at its declaration (line 7835) and builds `vDiff` with `FromSubtract`.
- EventHandler (159/167 to 164/167): the constructor initialises `m_pPed` in its initialiser list (stored before the
  history's members); `ComputeEventResponseTask` follows; `ComputeCreatePartnerTaskResponse` returns early on a null
  partner (`docs/symptoms/arm64-store-sinking-shows-early-return-or-nesting.md`); `HandleEvents` records
  `pTaskEventResponse` (the `csel` picks it).
- TaskGoTo (378/395 to 390/395): the blending resets in `CreateFirstSubTask` and `SetTarget` store the four zeros
  before the two flags (the constructors keep the flags first); `GetLastWaypoint`/`GetNextWaypoint` test the
  fallback case first; both `CalcBlendRatio`s subtract inside the `Max` (`a - m`, line 2680 column 77);
  `CTaskComplexFollowNodeRouteShooting::ControlSubTask` uses `AddTaskSecondaryAttack`.

## Learned

See the two symptom files. Store sinking on arm64 tells an early `return` or a nested `if` from an `else if` chain
that armv7's code doesn't show.

## Left

- EventHandler: `ComputeDraggedOutCarResponse`, `ComputeVehicleDamageResponse`, `ComputePedEnteredVehicleResponse`:
  the same store-sinking difference in their `switch`es, in both directions (the original sinks some cases' stores
  into one block where ours doesn't, and keeps apart the cases ours sinks). Only one conditional predecessor is
  allowed per join, so the original's case bodies end differently (**unconfirmed**; compare the IR's join blocks).
- TaskGoTo: `CTaskComplexFollowNodeRoute::ComputePathNodes`: the ped position for `v1` is loaded before the node's
  coordinates in ours; the DWARF has `GetCoors` (line 2792) before `v1` (2793), but moving the call first makes the
  function 40 bytes longer. Everything else `funcdiff` lists for TaskGoTo.o are COMDAT copies of other objects.
- TaskAttack: not started (29 functions of its own differ).
- Spellings the bytes don't fix (**unconfirmed**): `!(x < 996)` against an empty `if`/`else`;
  `vec2DStickVector.x * -0.08f * MAX(...)` against `-0.08f * vec2DStickVector.x * MAX(...)` or a parenthesised
  product; the line 2009 column (64) fits none of them with the names we have.
