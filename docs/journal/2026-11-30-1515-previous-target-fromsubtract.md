# 2026-11-30: ControlSubTask's vPreviousTarget use as a FromSubtract into the function's vDiff (#2023)

**Done:** `CTaskComplexGoToCarDoorAndStandStill::ControlSubTask`'s empty `if (iNewTargetDoor != iPreviousTargetDoor
|| vNewTarget != vPreviousTarget) { }` (FAKEMATCH) is now `vDiff.FromSubtract(vNewTarget, vPreviousTarget);`, into the
function-level `vDiff` (DWARF line 396). Both builds stay identical; `cuenums --brief` is 0/0/0 and `dwcmp` reports
`ControlSubTask` OK on both targets.

**Decided (maintainer):** neither binary shows what read `vPreviousTarget` (any use gives the same bytes, rows and
DWARF), so this is the maintainer's choice of placeholder. It is preferred to the empty `if` because it also gives
the DWARF's otherwise unused `vDiff` a use, as the seat != 0 branch does with its own `vDiff` (566-567, whose
`FromSubtract` likewise left no code and no inlined-call entry). The source comment marks it unconfirmed.

**Learned:** a `[no location]` local in this DWARF can't show whether it was used: `vPreviousTarget` is
`[no location]` although something read it (arm64 is 12 bytes short without a read).
