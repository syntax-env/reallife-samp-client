# 2026-10-31: TaskGoTo traces (#174, 377 → 378 of 383); EventHandler (#116) not improved

**Done (chunk #174, `wip/Code/Task/TaskGoTo.cpp`):**

- **CTaskComplexGoToPointAnyMeans::CreateNextSubTask** matches with the DWARF's shape: `CTask *pNextSubTask = NULL`,
  a `CreateSubTask` call per case, `return pNextSubTask;` (no `iSubTaskType`, which the DWARF doesn't have). What
  was left was the if-converter predicating the 0x387/0x38a compares. `-print-after-all` showed the two FINISHED
  case blocks merged by the first branch folding (they were layout neighbours), which makes the triangle
  `-debug-only=ifcvt` then converts. All 720 case orders compiled with the debug clang (1.3 s each, 8 at a time):
  52 match, every one with FOLLOW_NODE_ROUTE first, as the line table says (one simple case before ENTER_CAR's test
  at 5409). The order kept is follow, enter, drive, leave, go to point, create car (the task chain). The sunk call
  carries CREATE_CAR's first call's line, as the original's 5430 does, but the original has 14 more lines in the
  switch than this layout (comments?), so the order among the 10 orders with ENTER_CAR second is **unconfirmed**.
  New symptom `case-order-decides-if-conversion-through-early-tail-merge.md`.

**Learned:**

- `CTaskComplexFollowPatrolRoute::CreateFirstSubTask`: replacing the final IR's `uselistorder` for the loop counter
  with each of the 24 orders (compiled with `-disable-llvm-passes`) shows what has to hold: the newest use must be
  Get(i0)'s y or z GEP. `-opt-bisect-limit=N` with `-emit-llvm-uselists` at each of the function's passes (a small
  script reading the directives) shows where ours comes from: instcombine after inlining leaves
  [x, z, y GEPs, add, cmp]; the first loop's rotation rewrites each use to the new header phi in list order, which
  reverses the list, so the add (the oldest use, from the frontend's `i0 + 1`) ends up first. No source shape tried.
  `CTaskComplexFollowPointRoute::CreateFirstSubTask` (580/572) probably has the same cause.
- `LookForChatPartners`: after PHI elimination the `return false` edges from the entry tests and from IsVeryBusy are
  split critical edges sharing one `r4 = 0` block, and LaRiotsActiveHere's block materialises the zero itself; the
  original keeps the zero in IsVeryBusy's block (its edge not split). Not solved.
- EventHandler (#116, on a branch over #961): no function improved, so no pull request.
  - `ComputeSpecialResponse`: `-debug-only=branchfolding` (between the Prologue/Epilogue and Control Flow
    Optimizer dumps of `-print-after-all`) shows ours merging the Run/Sprint attractor tails first (4 instructions:
    move-state store, vtable add, two stores) because the vtable's GOT load is scheduled before the move-state
    store; in the original it comes after (the move-state store sits between `ldr r1, [pc]` and `add r1, pc`), so
    Run, Sprint and FleeScene share `ldr [GOT]; adds #8; str; str` instead. The FindPlayerPed `str r5` tails are then
    merged in a second round with ArrestPed's block. The scheduling difference wasn't traced to the source.
  - `ComputeKnockOffBikeResponse`: SimplifyCFG's SinkCommonCodeFromPredecessors sinks the drowning arms' response
    stores, as the draft says (the trace has `SINK:` lines for response stores, not pinned to this function: **unconfirmed**); the original keeps a store per arm, each followed by a branch
    to the same join. Shape not found.

**Next:** FollowPatrolRoute: a source order that makes a y/z GEP's use older than the add's before rotation (or
recreates one after it); then FollowPointRoute and the FollowNodeRouteShooting pair. EventHandler: why the original keeps
KnockOffBike's drowning stores apart; the Run/Sprint schedule in ComputeSpecialResponse.
