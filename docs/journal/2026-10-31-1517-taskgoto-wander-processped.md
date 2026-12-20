# 2026-10-31: TaskGoTo.cpp 377/383 (Wander::CreateNextSubTask and GoToPoint::ProcessPed match)

**Done (chunk #174, `wip/Code/Task/TaskGoTo.cpp`, 375 → 377 of 383):**

- **CTaskComplexWander::CreateNextSubTask**: the scratch-head/go-to chain's four `CreateSubTask` calls are one
  out-of-line call in the original (argument chosen per arm, line 3121), where an `iSubTaskType` local the DWARF
  doesn't have stood in. The line table's columns (conditions at 22 and the `&&` at 40, one level shallower than the
  draft) give an `else if` chain after `if (m_NextNode == lastNode)`, with a call per arm. That form only merges the
  calls if the sequence arm returns its task (`return pTaskSeq;`): otherwise it joins the arms' block and the first
  SimplifyCFG (before inlining) can't sink the calls (`docs/symptoms/returning-arm-lets-early-sinking-merge-calls.md`).
- **CTaskSimpleGoToPoint::ProcessPed**: three logic shapes from `dwcmp`/`locals.py`: `dz` is
  `CMaths::Abs(vPedPos.z - vTarget.z)` (Abs inlined at its declaration line 293, `vTarget.z` at column 51) and the
  height test is `dz < 2.0f`; `vDir` is declared before vDiff's `FromSubtract` (291, 292) and set per component;
  the heading goes through `SetDesiredHeading` (inlined at 422). The register swap the TODO described is gone.
- **CTaskComplexFollowPatrolRoute::CreateFirstSubTask** (still same size, registers swapped): `i1` is
  `(i0 + 1) % N` (its compare and select have no line in the original, as in FollowPointRoute's), and the code
  after the empty-route test is in an `else` block (the DWARF's block, the `for` at column 3). Its optimised IR
  emitted as text and compiled with `-disable-llvm-passes` matches, while the frontend IR through the whole
  pipeline doesn't: only the in-memory use-list order of the loop counter differs, created by some pass.

**Learned:** `dwcmp`'s "call moved"/"calls-missing" lines on a same-size near miss were both logic slips here (an
`Abs` applied at the test instead of the declaration, a direct member store instead of the inlined setter).
PR #925's `CVector::Magnitude`/`CVector2D::Normalise` bodies don't change this unit's bytes.

**Not improved:** chunk #138 (`Init_overlay.cpp`, 34/37): `CTimeCycle::Initialise`'s colour-grade sum and `w`
adjustment lines match the original's columns exactly (3763-3768), so its swapped spill slots (GOT loads hoisted
green, blue, red where the original has green, red, blue) come from a pass, not the statements; LoadMeleeData not
retried. `CTaskComplexGoToPointAnyMeans::CreateNextSubTask`: the DWARF's call-per-case form is 136 bytes (the
ENTER_CAR vehicle test becomes a select) whatever the arm shape; IR branch weights on the switch and phi orders
didn't give the original's non-if-converted compares. `LookForChatPartners`: IR phi orders and branch weights on the
early tests don't move the shared zero.

**Next:** FollowPointRoute/FollowPatrolRoute's loop-counter use-list order (find the pass with `-print-after-all`
and `-emit-llvm-uselists`), then the FollowNodeRouteShooting pair follows FollowPointRoute's size.
