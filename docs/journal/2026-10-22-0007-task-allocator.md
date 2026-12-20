# Code/Task/TaskAllocator taskallocator from source

## Done

- `src/Code/Task/TaskAllocator/taskallocator.cpp`: all 56 functions match, so chunk #182 (the TaskAllocator
  directory) is done with `formation.cpp` from the last session.
- `taskallocator.h` now has every allocator class from the reference, with the inline `GetType`s,
  `CTaskAllocator::ProcessGroup`/`Abort` and the inline destructors the deleting destructors' line numbers point to.
- `TaskBasic.h`: `CTaskSimpleNone` (inline constructor only) and `CTaskComplexBeInGroup` (with `GetGroupID`).

## Learned

- `TaskIsFighting` and `CTaskAllocatorAttack::AllocateTasks` are inlined into their callers and also have
  out-of-line copies; written `inline`, they became COMDAT sections and the link shifted
  (`docs/symptoms/inline-helper-also-out-of-line.md`).
- Defining `CTaskSimpleLookAbout`'s constructor inline in `TaskAnims.h` reordered `TaskAnims.cpp`'s weak copies,
  though that unit doesn't call it (`docs/symptoms/weak-copies-out-of-order.md`). It's defined in
  `taskallocator.cpp` for now, with a comment.
- `CTaskAllocatorKillThreatsDriveby::AllocateTasks` only matched with the group and membership taken before the
  `m_pThreatPed` check (the table's "load before an early return" row); the two `KillThreatsBasic` versions
  match with the check first.
- `ComputeClosestPeds` falls back to the other group's first live follower (members 0–6) when its leader is dead.

## Next

- Making `TaskAnims.h`'s macro-made classes (`CTaskSimpleLookAbout` and its siblings at line 419) fully inline as in
  the original would let the constructor move back there; check `TaskAnims.cpp`'s weak-copy order when trying.
- Other unclaimed chunks: #178, #181, #171, #158, #156.
