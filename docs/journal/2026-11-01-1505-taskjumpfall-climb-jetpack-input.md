# 2026-11-01: TaskJumpFall, ProcessControlInput, ProcessFall and CreateNextSubTask match (#175)

## Done

- `wip/Code/Task/TaskJumpFall.cpp`: 199 to 202 of 206 compiled functions matching. Matched
  `CTaskSimpleJetPack::ProcessControlInput` (was 1924 against 1896 bytes), `CTaskSimpleFall::ProcessFall` (368 against
  376) and `CTaskComplexInAirAndLand::CreateNextSubTask`.
- `CTaskSimpleClimb::ProcessPed` from 2476 to 2484 of 2496 bytes (only the vehicle test after the abort is left, see
  the draft's first comment); `ScanToGrabSectorList` and `ProcessThrust` reshaped from the DWARF (same sizes).
- Logic fixes for the port, all from the line table's columns and the original's branches:
  - Climb::ProcessPed: the finished test runs only when the position changed this frame (`bDoThePositionChange &&`);
    bWasStanding is set in both finished branches; fDiff is reused for the move speed's magnitude.
  - ProcessControlInput: the second keyboard block's thrust is `brake ? -1 : (accelerate || stick y) ? 1 : 0`, the
    strafe decay after the hover block is an `if` (not an else), the look tests are nested in
    `m_nThrustFwd != 0 || !standing` with ABS (same behaviour), and the stick vector is scaled by 1/128 at the start
    of the keyboard and the plain branches.
  - ProcessFall: no return after the fall-anim blend; the speed-up test is its else-if.

## Learned

- Two new symptom files: an int `abs()` against the ABS macro (`cmp #-1; rsble` against `cmp #0; rsblt`), and a
  flag-guarded test (`cmp r10, #1` before a test whose value is known) that was a missing `&&` term.
- Columns decided most shapes again: an `else if(` at column 10/11 (a `\telse if(`), the first operand of `&&`/`||`
  at the operator's column (the 0.8 test's `!pFallingAnim` first), a member's load at the member name (m_fFallVel
  read directly, 10 characters between the load and the `<`), `-0.75f*THRUST_MAX_ANGLE * moveBlendRatio` from the
  `*` columns.
- `a - 0.1f*ts` gives the same `vadd` with a `-0.1` pool constant as `a + ts * -0.1f`; the columns (the operator at
  the `-`, the `*` five characters later) say the original wrote the subtraction.
- In ScanToGrabSectorList the piece-type tests are bit-test switches whose branches sit at column 7 of their lines;
  probably `switch` statements at six tabs, not tried yet.
- ProcessThrust: the DWARF's GetMoveSpeed inline (4024) covers the original's late `add r6, r5, #0x48`
  (Physical.h:169): the reference's GEP is shared with the later uses and rematerialised; ours keeps it in r8.

## Next

- Climb::ProcessPed's 12 bytes: find why the original's GVN keeps the type reload at 2498 (IR surgery on a wider or
  differently typed load).
- ScanToGrabSectorList with switches for the piece tests; InAir::ProcessPed's vecStart/vecEnd (CVector(x, y, z), no
  operator+); ProcessThrust's r8.
