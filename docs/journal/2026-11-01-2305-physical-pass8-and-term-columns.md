# 2026-11-01: Physical.cpp pass 8: both AttachEntityToEntity overloads match (chunk #128)

**Done:** `wip/Code/Core/Physical.cpp` from 62/67 to 64/67.

- `AttachEntityToEntity(CEntity*, CVector, CVector)` and `(CEntity*, CVector*, RtQuat*)` (each 2 bytes short): the
  condition ends `GetIsTypeObject() && !m_nPhysicalFlags.bHangingPhysics`, not the other way round. The hanging test's
  `cbnz` row (5566:23 and 5620:23) is the column of the `&&` after `\t&& GetIsTypeObject()` (17 characters from
  column 5), which pass 7 read as the `bHangingPhysics` member. With the terms in that order the type and hanging
  tests are folded into one `and i1` (the hanging bit's load is forwarded, so its block is speculatable), Reassociate
  puts the hanging test first, SelectionDAG splits it again (the first branch keeps the folded `br`'s column), and the
  type test, the split's second piece at 66.7%, gets its stores predicated (`itttt eq`) as in the original. pEnt's
  bInfiniteMass test stays a plain branch, so its load is narrowed to `ldrb` as in the original. New symptom file:
  `docs/symptoms/split-and-branch-column-is-the-folded-ands-column.md`.
- How it was found: IR surgery on the optimised IR putting all three tests (pEnt's bInfiniteMass, hanging, type) in
  one `and` chain gave the original's layout but for the narrowing, which pointed at the if-converter's probabilities
  and so at a split `and`; recounting the column then gave the source.

**Learned (still not matching):**

- `ApplyCollisionAlt`: nMaybeDoLessBouncyCollision's =2/=3 debug values (five constant ranges in the original, three
  in ours) are lost at the first SimplifyCFG after inlining. The JumpThreading before it threads the
  `== 2 || == 3` test, so the `*= 1.7f` and `*= 1.4f` blocks become the only predecessors of the Abs tests and
  SinkCommonCodeFromPredecessors sinks their fmul (a phi of the constants), leaving the blocks empty; they're removed
  with their debug values. In the original the constants are loaded at 2764:18 and 2774:18 (the `*=`), so those
  blocks still held their fmul at ISel and the shared `vmul` (line 0) is the machine tail merge. What delays the
  threading or the sinking isn't found (`== 3 || == 2`, the `*=` before the assignment and fSpeedForAudio declared
  earlier change nothing). This is probably also what swaps fMass and the 1.0 constant between s16 and s18.
- `ApplyCollision(CEntity*)`: the surface types through `GetSurfaceTypeA()/B()` (as ApplyCollision(CPhysical*)'s
  matching calls spell them) don't move the ReportCollision divisions. The order in the call blocks is the post-RA
  scheduler's (the two call tails are merged before it runs). Calibrating with ApplyCollision(CPhysical*)'s matching
  calls (column 154 for the `/` against 172 counted from our text with getters), the original's argument text is ~16
  characters shorter than ours in both functions, so it isn't the getters alone.

**Next:** ApplyCollisionAlt (what keeps the 2/3 blocks to ISel), ProcessCollisionSectorList (+128),
ApplyCollision(CEntity*)'s report scheduling.
