# 2026-11-02: nonmatching triage batch B (tasks and peds)

**Done**

- `TaskSeekEntity.cpp` (#1278): both rows are gone and the unit builds from `src/` as a whole.
  - `CTaskComplexFollowPedFootsteps::ControlSubTask` already matched on main with both compilers. A header change
    since the row was written must have fixed the one-instruction schedule. Only the row was removed.
  - `CreateNextSubTask` matches. The SEEK_ENTITY case returns STAND_STILL after `vDiff`'s `{}` scope closes
    (`docs/symptoms/two-returns-in-a-locals-scope-sink-into-one-call.md`). `dwcmp --scopes --loclists` is clean.
- `TaskCarUtils.cpp` (#1315): the two rows stay, with DWARF-backed changes.
  - `GetPositionToOpenCarDoor`: lines 957 and 961 are `vecPositionOfCar = vehicle.GetPosition();` (the `=` at
    column 20), then `+= vecPositionOfCar`. The mnemonic idiff is now 1.000 (from 0.972), and the DWARF agrees.
    What's left is register allocation: the result pointer and pModelInfo swap r4/r5, and the bike branches' s2/s4
    and s6/s8/s10.
  - The windscreen branch's negations come before the seat position (lines 794-795 vs 796). This changes no code.
  - `CTaskUtilityLineUpPedWithCar::ProcessPed`: `fGravityZStep = pPed->m_vecMoveSpeed.z + step`, which is then
    stored to the move speed. Its location list now matches (d1). This changes no code.
- `PlayerPed.cpp` (#1217), `ProcessControl`: `float targetHealth = 1.0f;` (the last else's assignment is dropped),
  plus one bare `{}` block from `if (pPad)` (line 917) to the end of vec2DMoveSpeed's if/else (1013). The DWARF's
  block for vec2DMoveSpeed starts at 917's test and encloses WepType's and fCamHeading's blocks. A block around
  vec2DMoveSpeed alone (the triage's suggestion) still fails `--scopes`. `dwcmp --loclists --scopes` is now clean,
  and the code is unchanged. The block-placement tie at 962 is left.
- `PedGroup.cpp` (#1275), `ComputeResponseLeaderEnteredCar`: `iSeat++` moved after `pLastFollower = pFollower`. The
  line table needs `iSeat++` last (1860), then `}`, `else`, `{` and taskLeaveAnyCar on 1864. This changes no code.

**Learned**

- PedGroup's latch compare: in ours, LoopSimplify's SeparateNestedLoop places `while.cond.outer` after
  `if.end161` (the seat path's end), because the block before `while.cond` is the third for loop's latch. The empty
  `for.end` is removed by the SimplifyCFG after the module-level InstCombine (keep-loops only protects headers).
  So neither the preheader nor the new block counts as "well placed". At ISel the outer latch's true successor
  (`while.body.lr.ph`) is then its layout successor, and the compare is inverted (`cmp #5; ble`). For the original's
  `cmp #6; blt`, an outside predecessor must sit right before `while.cond`. None of these change the IR: `else
  continue` on either `if`, `if (!pFollower) continue;`, a `continue` after either branch, a `for (iMember = 0;
  iMember < 7;)` loop, or `orderedMembership[iMember++]`.
- CreateNextSubTask's select: clang's cleanup for a scoped local gives the two returns a join block of their own.
  SimplifyCFG's `SinkThenElseCodeToEnd` only sinks a join's predecessors as a group, so a third predecessor or a
  different successor stops it.

**Next**

- PedGroup `ComputeResponseLeaderEnteredCar`: find what leaves a non-empty block between the third
  `orderedMembership` loop and the while loop. One way is IR surgery: keep a dummy instruction in `for.end41` and
  see if the original's code follows.
- TaskCarUtils: the r4/r5 and s-register swaps in `GetPositionToOpenCarDoor`. The DWARF is now clean, so try
  declaration and statement order around pModelInfo and the bike branches.
