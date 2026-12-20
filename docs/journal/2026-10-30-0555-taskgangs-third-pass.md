# 2026-10-30: TaskGangs third pass in wip (#173)

## Done

- `wip/Code/Task/TaskGangs.cpp` went from 193 to 203 of 208 functions matching. New matches:
  `CTaskGangHassleVehicle::CalcTargetOffset`, `CreateFirstSubTask` (which inlines it) and `CreateNextSubTask`;
  `CTaskComplexTrackEntity::CalcTargetPos`; `CTaskSimpleDoHandSignal::ProcessPed`;
  `CTaskComplexGangJoinRespond::CreateNextSubTask` (without the FAKEMATCH local of #601);
  `CTaskComplexGangLeader::TryToPassObject`; `CTaskComplexProstituteSolicit`'s three destructors.
  `CTaskComplexProstituteSolicit::IsTaskValid` and `ControlSubTask` got closer (bottom half of IsTaskValid and the
  ControlSubTask frame size now match). `make` is identical; the unit stays in `wip/`.
- `CVehicle::UsesTandemSeating` (`src/Code/Vehicles/Vehicle.h`) is now only the handling flag test. The bike test it
  had belongs to its callers: `wip/Code/Task/TaskCarUtils.cpp` now writes
  `GetBaseVehicleType() == VEHICLE_TYPE_BIKE || UsesTandemSeating()` at each call (36/41 there, as before).

## Learned

- The DWARF's locals, written as declared, were again most of the fixes: `CalcTargetOffset`'s unused `forward` and
  `right` and its `colModel` pointer; `CalcTargetPos`'s `right`/`forward` block and the `pVehicle`/`pPed` blocks,
  which are the cases of a `switch (m_pEntity->GetType())` (one `GetType` inline; the switch's two cases fold into
  `(type & 6) == 2`). Compiling the `if`/`else if` form gave the same code but a different column for the test.
- Compares of a call's result against an immediate carry the branch's column (the condition's start), not the
  operator's: `cmp.w r0, #0x1aa; bne` at the column of `pTask`. Compares against a register (`movw r1, #...; cmp r0,
  r1`) carry the operator's column, and the branch the condition's. So only the second kind tells the operator.
- `if/else` chains with a return in each branch (`CTaskGangHassleVehicle::CreateNextSubTask`) re-test a pointer the
  original re-tests (`ldr r0, [r4, #8]; cbz r0`) where one `||` condition doesn't.
- An inline's DWARF ranges tell which instructions are its own: `UsesTandemSeating`'s copies never cover the bike
  test before them (`docs/symptoms/inline-range-shows-callers-own-test.md`).
- Symptoms: `zeroed-member-added-into-keeps-zero-add.md`, `local-vector-on-stack-through-a-conditional-lvalue.md`,
  `return-constants-kept-in-a-register.md`; `new-argument-computed-before-allocation.md` now has the two-`return
  new` form for GangJoinRespond.

## Next

- `IsTaskValid`: clang folds the `bInVehicle` and `bIsBeingArrested` tests into one masked compare because both come
  from one load of the flags' `i128` storage; the original branches twice. Every source order tried (one condition,
  separate `if`s, `else if`, nested, through `pPlayerPed`) folds. The line table has the `pPlayerPed` compare at line 0
  and the `bInVehicle` test at 4745 with `pPunterPed` at column 21 (`\t\tif (pPunterPed && ` or similar):
  **unconfirmed** reading.
- `ProstituteSolicit::ControlSubTask`: GVN doesn't PRE the flags load of the 5204 test in ours (the load sits behind
  the `bPadQuitPressed` test, which `PerformLoadPRE` won't hoist over). `-mllvm -print-after-all` shows where.
- `GangFollower::ControlSubTask` and `GoToPointFine::SetBlendedMoveAnim` are same-size register swaps: candidates for
  `config/nonmatching.csv` once the rest matches.
- The CreateTask inlines: their bodies start with a data-fence read not yet in any header; only checkable once
  `Task.cpp`'s `CTask::CreateTask` is decompiled.
