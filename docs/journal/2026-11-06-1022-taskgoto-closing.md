# 2026-11-06: TaskGoTo closing pass (#1642)

**Done.** TaskGoTo.cpp/.h on top of #2366: the DWARF's scopes (loop counters, `pReturnTask`, the prostitute
scan's `pEntity`/`pNearbyPed`, `r` once per blending block, the `iSubTask`/`iSubTaskType` blocks, `v` in
ComputeRoute), `CreateSubTask(TASK_SIMPLE_STAND_STILL)` and `ComputeTargetPos` where the original inlines them,
`CTaskComplex::MakeAbortable` in GoToPointUntilCollision, WanderCop::CreateFirstSubTask and GotoDoorAndOpen's
CreateNextSubTask in the line table's order, FollowPatrolRoute::GetSubTaskType's increment as FollowPointRoute's,
the two Serialize bodies with an entity slot as guard-and-return, AvoidOtherPed's `static const` locals and `p` as a
`CTask *`; names (`TICKET_*` for FollowPatrolRoute's modes, `ABA_FLAG_*` for the named-anim flags, `GCOMMAND_*`,
`WEAPONSKILL_STD`, `ANIM_STD_RUN`/`RUNFAST`, `PFGRAPH_PEDS`); comments. Shared headers: `CAnimNameDescriptor`'s
`operator=` through `From`, `CPointRoute`/`CNodeRoute::Reverse` as the DWARF has them (Route.h). cuenums: 40/40
enums; dwcmp: what's left is other units' copies and location-list hints (the PR lists them).

**Learned.**
- **A file-scope initializer's order shows how it was written.** `__cxx_global_var_init` (no suffix) in the original
  was `g_PedIkDiffDot`'s, ours was `ms_pointRoute`'s: `static const float x = cosf(...)` is deferred (clang sees no
  side effects in a const builtin, so the variable is emitted at its first use, last), while `CMaths::Cos(...)` is a
  call clang can't prove pure, so the initializer is emitted where it's defined. The line's column (63:30, no
  `static`) agreed. The folded inline leaves no inlined-subroutine DIE, so the DWARF doesn't show the call itself.
- **An entity-slot local at function scope in a Serialize** means the type check is a guard that returns, not an
  `if`/`else` round the saves (a compound statement with a local gets a lexical block).
- **dwcmp's leftovers can be another unit's copy**: `llvm-dwarfdump --lookup=ADDR` on the original names the CU that
  owns a COMDAT function. CTaskComplexSeekEntity<CEntitySeekPosCalculatorFixedPos>'s members are savegame_overlay's,
  WanderMedic's Clone/destructor TaskEmergencyServices', WanderCop's destructor setpieces'.
