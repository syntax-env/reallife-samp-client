# 2026-11-29: #2023, ControlSubTask's scopes and IsVehicleInRange's locals (the FAKEMATCH stays)

**Done:** in `src/Code/Task/TaskCarAccessories.cpp`, two DWARF fixes found while re-reading #2023's function
(bytes unchanged; `make` and `make ARCH=arm64` identical):
- `CTaskComplexGoToCarDoorAndStandStill::ControlSubTask`'s `TASK_COMPLEX_FOLLOW_POINT_ROUTE` case is a braced
  block with early `break`s: the original has `blocked` (429) and `vDiff` (437) in one block, the case's (from 418),
  and the tests at 420, 430 and 438 at one column (`:8`), where our `else` blocks nested `vDiff` two deep
  (`dwcmp --scopes`: `scope! vDiff:437`, `blocks-extra:1`).
- `IsVehicleInRange` takes the original's locals, `const CVector &vVehiclePos` (157), `const CVector &vPedPos` (158)
  and `CVector vDiff` (159), with `vDiff.FromSubtract(vVehiclePos, vPedPos)` (the inlined `FromSubtract` at 160);
  ours had `operator-`. `FromSubtract(vPedPos, vVehiclePos)` misses (102 bytes, first difference at +0x36).
`dwcmp -a --loclists --inlined --types --scopes --frame` on the unit: 41 functions not OK to 39 on armv7, 42 to 40
on arm64 (`ControlSubTask` and `IsVehicleInRange` now `OK`; `CreateFirstSubTask` loses its `FromSubtract` lines).

**Learned (the FAKEMATCH):** the function-level `vDiff` (396, `CVector vNewTarget, vDiff;`, `[no location]`) is
used by no statement in our source: the two branches that subtract (437, 566) declare their own. A
`vDiff.FromSubtract(vNewTarget, vPreviousTarget);` in place of the empty `if` would use it and `vPreviousTarget`
at once, and matches armv7 and arm64 with the same DWARF and rows as the empty `if` (only line numbers move). It's
the file's own pattern (`CVector vDiff; vDiff.FromSubtract(vNewTarget, m_vTarget);` at 566-567, a block at a deeper
indent after it at 571). **Unconfirmed**: no binary tells the two apart, so the empty `if` stays FAKEMATCH.

**Next:** `CreateFirstSubTask` still has `scopes:iPassengerIndex,blocked` (`blocks-missing:2`): its seat != 0 path
probably sits in an `else` block in the original. It's one of the two functions that need `clang.exe`.
