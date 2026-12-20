# 2026-10-30: Code/Task/TaskBasic.cpp drafted (#166)

## Done

- `wip/Code/Task/TaskBasic.cpp`: a first draft of the whole unit (61 task classes), functions in the original's
  source order. 598 of its 641 functions match (`tools/funcdiff.py`, C1/C2 aliases counted separately), the COMDAT
  `Clone`/`GetTaskType`/`MakeAbortable`/`Serialize` copies included; the static initialiser matches too. Not drafted
  yet: 17 large functions (listed in the file's first comment: `CTaskSimpleDead::ProcessPed`,
  `CTaskSimpleSitIdle::ProcessPed`, the Sunbathe, MobilePhone and InWater subtask functions, ...).
- `src/Code/Task/TaskBasic.h` rewritten from the reference header in the original's class order, with every class the
  unit defines and the inline bodies the original has in the header (`Clone`, `GetTaskType`, `MakeAbortable`,
  `Serialize`, a few constructors and getters), drafted from their out-of-line copies in `TaskBasic.o`. The
  `Serialize` bodies follow the pattern the other task headers use; the ones that save a ped save `-1` for a null
  pointer (`CTaskSimpleWaitUntilAreaCodesMatch`), `CTaskSimpleTriggerLookAt` saves its entity only if it is a ped.
- Other headers: `CTaskComplexLeaveCarAndDie`'s constructor (TaskCar.h), the eight `CTaskSimpleHit*`/`HitByGun*`
  constructors (TaskAnims.h) and `CTaskComplexGoToAttractor::GetAttractPos` (TaskGoTo.h) are inline now: TaskBasic.o
  inlines them. `CTaskSimplePlayerOnFoot::PlayerControlZelda` is public (`CTaskComplexUseGoggles::ControlSubTask`
  calls it). `make` stays identical; no other draft compiles differently.

## Learned

- `CPedFlags` has one two-bit field (`CantBeKnockedOffBike`), so a count of the one-bit fields is off by one after
  it: compute flag bits from the DWARF reference header, not by counting (`tools/dwarf2h.py` output has the widths).
- Two stores to different fields often come out in the opposite order of the source; swapping the two statements
  fixed several (`FinishAnim*CB`, `SetPartnership`, `ClearPartnership`, `CTaskComplexWaitForBus::CreateNextSubTask`,
  the IK `BlendOut`).
- `m_sitOnStep ? A : B` passed as arguments compiles to selects; the original has an `if`/`else` with two calls
  (`CTaskSimpleSitDown::StartAnim` and its siblings, `CTaskSimpleTired::StartAnim`).
- `tools/locals.py` gave `CTaskComplexDie::CreateFirstSubTask` its shape: one `pFirstSubTask` result, and a
  `CMatrix &mat = pPed->GetMatrix()` (CPhysical's, no allocation) loaded before the direction `switch`.
- Functions that tail-call or branch to another function of the unit (`b` without a relocation) only match once
  the layout up to the target matches, so they stay XX in a partial draft.
- **Unconfirmed:** `tools/dwarf2h.py --check-src` no longer compiles `TaskBasic.h` on its own: it now includes
  `Event/Events.h` (for `CTaskSimpleTriggerEvent`'s inline bodies), which pulls libc++'s `<exception>`, and the check
  fails there the way it already does for `TaskManager.h`. The layouts are unchanged; check with the check's
  generated file if it matters.

## Next

- Draft the 17 large functions, then the remaining ~40 mismatches (the file's first comment groups them).
