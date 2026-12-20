# 2026-10-30: TaskCollisionResponse.cpp second pass, 209 to 222 of 231 (#170)

## Done

- `wip/Code/Task/TaskCollisionResponse.cpp`: 222 of 231 functions match as `tools/funcdiff.py` counts them (209 of
  227 on `main`; the total grew with `CTaskSimpleHitFromBehind`'s inline copies). New matches: the whole
  `CTaskComplexWalkRoundBuildingAttempt` cluster except `ComputeRoute` (CreateSubTask, CreateNextSubTask with
  CreateSubTask inlined, CreateFirstSubTask, ControlSubTask, ComputeCrapRoute), `CTaskComplexHitPedWithCar::
  CreateSubTask`/`CreateFirstSubTask`, `CTaskComplexWalkRoundObject::ControlSubTask`,
  `CTaskComplexDiveFromAttachedEntityAndGetUp::CreateFirstSubTask`, `CTaskSimpleHurtPedWithCar::ProcessPed`.
  `CTaskSimpleKillPedWithCar::ProcessPed` and `CTaskComplexWalkRoundCar::ComputeRouteRoundBigCar` now have the
  original's size. The first comment lists what's left.
- `TaskAnims.h`: `CTaskSimpleHitFromBehind`'s `Clone`, `IsInterruptable` and `Serialize` are inline (all WEAK in the
  original, no key function).
- Most of it by two helper agents in scratch copies, merged with `git merge-file`.

## Learned

- A string literal promoted into a function's constant island means the original's object had a second user:
  `docs/symptoms/string-literal-in-the-constant-island-needs-a-second-user.md`.
- A helper called with constants in both arms of an `if`/`else` is merged by SimplifyCFG into one call with a
  variable argument, which then isn't inlined (565 against a threshold of 562); one call per arm assigning a local and
  `break` keeps both inlined (`WalkRoundBuildingAttempt::CreateNextSubTask`).
- Computing a constructor argument before `new` (the heading in `CreateSubTask`) lets the allocation stay in r0
  through the constructor's this-return; computed after, the shared result moves to r4 everywhere.
- The DWARF's block-local `CMatrix &mat` / `CVector diff` pairs (WalkRoundObject, WalkRoundCar ControlSubTask) and
  `newTaskType` locals give the structure; `CVector::FromSubtract`/`FromMultiply` in the inlined list mean the member
  was called, not the operator.
- `MIN(1.0f, x)` gives `it gt; vmovgt`, `MIN(x, 1.0f)` gives `it lt`, `CMaths::Min` gives `vmin`.
- `ComputeRouteRoundBigCar`'s DWARF has no outer result vector: each branch adds its own points (`v0, v1` in the
  first, `vTargetPos, v0` in the second); with that it has the original's size.
- Unconfirmed: `ComputeCrapRoute`'s `crapRouteMag = 0.7f` / `crapRouteHalfMag = crapRouteMag * 0.5f` (only 0.35f is
  in the code; the DWARF names both locals).

## Next

- `CTaskComplexWalkRoundCar::ControlSubTask`/`CreateFirstSubTask` (an int test the compiler hoists in ours but not in
  the original), `KillPedWithCar::ProcessPed`'s float registers (the DWARF details in the first comment),
  `WalkRoundBuildingAttempt::ComputeRoute` (&v1 kept in fp).
