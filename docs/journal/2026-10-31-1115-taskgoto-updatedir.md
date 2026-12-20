# 2026-10-31: TaskGoTo.cpp, UpdateDir (#174)

**Done:** `CTaskComplexWander::UpdateDir` matches (`wip/Code/Task/TaskGoTo.cpp`, 375 of 383). The min is derived
from the max: `iMin = (iMax == m_iDir) ? iNewDir : m_iDir` (`docs/symptoms/min-from-a-max-equality-test.md`).
The chunk stays open. Six functions are left, listed in the draft's first comment.

**Tried, no match:**

- `CTaskComplexFollowPointRoute::CreateFirstSubTask` (580/572). Emitting the IR with `-emit-llvm-uselists` and
  dropping one `uselistorder` directive at a time: only the loop counter phi's directive changes anything (568
  bytes). All 24 orders of its four uses give 568 or 580, and dropping every directive gives 568. So the counter's
  use-list order is part of the difference, but not all of it. **Corrected:** the note that compiling the function's
  own optimised IR gives the original's 572 doesn't reproduce with the current headers and the original's compiler.
- `CTaskComplexFollowPatrolRoute::CreateFirstSubTask`: the DWARF has the locals in a block (+0x2c..+0x232). Putting
  them in an `else { }` or a bare `{ }` after the early return changes nothing (same r4/r5 swap).
- `CTaskComplexGoToPointAnyMeans::CreateNextSubTask`: the DWARF has a `pNextSubTask` local (5402) and the merged
  tail call is on line 5430. A `pNextSubTask = CreateSubTask(...)` per case with one `return pNextSubTask` gives 136
  bytes against 138: the two `bInVehicle` cases get merged. Reordering or merging the two `TASK_FINISHED` cases
  in the draft's form changes nothing.

**Next:** FollowPointRoute's and FollowPatrolRoute's `CreateFirstSubTask` share a loop shape and the same
register swap, so one cause probably explains both. Next, try the uselistorder of the `select` that computes `i1`
together with the counter's.
