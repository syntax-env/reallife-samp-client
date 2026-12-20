# 2026-10-30: TaskSeekEntity ControlSubTask condition (#181, still in wip)

Third pass over `wip/Code/Task/TaskSeekEntity.cpp` (67/72, unchanged).

## Done

- `CTaskComplexFollowPedFootsteps::ControlSubTask` (same size) is down from 24 differing lines to one misplaced
  instruction: the `d2d < 1.0f && CMaths::Abs(...) > 2.0f` test now checks d2d first, as the original does, with
  `CMaths::Abs(vec.z)` instead of `diff.z`. What's left: in the jump-threaded `Add(pos)` for an empty route the
  original puts `movs r1, #1` (the new size) before the three point stores, ours after the first.

## Learned

- Why the operand matters (from `-print-after-all`): with `diff.z` (an SSA value) the `&&`'s right-hand block is
  just `fabs` + `fcmp`, so SimplifyCFG folds the two tests into an `and i1`, and Reassociate then sorts the `and`'s
  operands by rank. The `fabs` call sits in the later block, so its compare ranks higher and goes first, and the
  backend splits the `and` in that order. `vec` lives in memory (it's normalised through a pointer later), so
  `vec.z` adds a load to the right-hand block, which is then too big to fold. The test stays two branches in source
  order, and GVN later forwards the load (`vec = diff` just before). The `ABS` macro also restores the order (its
  select is three instructions) but changes registers, and the DWARF has an inlined `CMaths::Abs` at line 1113. Which
  variable the original reads is **unconfirmed**: the values are equal and the line table's columns don't reach the
  argument.
- The DWARF puts `d2d`'s only location right after the `vsqrt` in the condition's block (sunk), and the line table
  shows lines 1084-1087 (the line-of-sight refresh) before the declarations at 1090-1092, so `newtime`/`deltatime`
  aren't what the LOS test uses in the original (**unconfirmed**; the draft still uses them).

## Next

- The `movs` placement (maybe one shared `Add(pos)` reached from the empty-route test, jump-threaded, instead of
  two calls); CreateNextSubTask and the CFollowLeaderOffSets constructor as in the draft's first comment.
