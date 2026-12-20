# TaskBasic.cpp with the debug compiler (chunk #166)

## Done

- `wip/Code/Task/TaskBasic.cpp`: 666/685 → 673/686 matching functions (funcdiff on the draft; the new one is the
  drafted `CTaskComplexSunbathe::ControlSubTask`). Stacked on #955 (on #954).
  - `CTaskComplexUseSequence::MakeAbortable`: the local is `b` (DWARF) and the condition starts with it,
    `if(b && pEvent && pEvent->GetEventType()==CEventTypes::EVENT_DAMAGE && ...)`: the line table has `b` at column 5
    and the first `&&` at 7, `GetEventType` at 28 and the next `&&` at 70, which only fits that text. The `b` test
    is merged with the `pEvent` test, so the original's `cmp r5, #1` (at line 0) comes after `cbz pEvent`.
  - `CEventDamage::HasKilledPed()` (shared `src/Code/Event/Events.h`) is now
    `m_pedDamageResponse.m_bKilled && m_bWitnessedFirstHand`: the original's inlined copies load
    `m_bWitnessedFirstHand` inside the inline's range at Events.h:691:73 (`m_bKilled` at 60, `&&` at 70), and every
    user in `src/` and `wip/` wrote `HasKilledPed() && m_bWitnessedFirstHand`. The redundant `&& m_bWitnessedFirstHand`
    is gone from `Events.cpp`, `TaskPolice.cpp`, `TaskCar.cpp` and TaskBasic; `make` stays identical. The drafts other
    sessions hold (EventHandler, TaskJumpFall, TaskPlayer, TaskAttack, TaskCarAccessories) still have it (same code,
    redundant): drop it when they're next edited.
  - `CTaskComplexUseEffect::CreateFirstSubTask`: `if (m_bAbort) ... else if (m_pEntity || GetIndex(...) >= 0)` with
    `m_pAttractor = NULL` in both other arms (merged at line 0), and two `RegisterPedWithAttractor` calls (lines 3174
    and 3183, `m_pEntity` or `NULL`), sunk into one (`docs/symptoms/two-calls-sunk-into-one-with-a-phi-argument.md`).
  - `CTaskComplexUseEffect::MakeAbortable`: the DWARF's locals (`pTaskGoto`, `const CVector &vAttractPos`,
    `const int eventType`, one `vDiff` reused with `FromSubtract`, `float f2` reused for the second distance,
    `pEventCollision`, `pCollisionPed`) and the nesting from the line table (the event type tested after the task
    type, in the block).
  - `CTaskComplexUsePairedAttractor::ControlSubTask`: case order from the line table (SCRIPTED at 4327, WAIT at
    4354, PARTNER at 4437, which gives the original's compare order f7, f8, f9), `0 == m_pPartnerPed` tests with their
    own arms, `FindTaskActiveByType` (the DWARF's inline) and the leader/partner wait test as two calls (4393, 4415)
    merged into one with a selected type.
  - `CTaskComplexUsePairedAttractor::SeekPartnership`: the DWARF's locals, `pPartnerEffect` computed before
    `GetPedAttractorManager()` (the original's `add.w r4, ...` before the call).
  - `CTaskComplexSunbathe::ControlSubTask` drafted from the binary (matches; the flag at `+0x48c` bit 20 is
    `bFallenDown`, the task type 418 `TASK_SIMPLE_SUNBATHE`).
  - `CTaskComplexUseSequence::CreateFirstSubTask` matches only as `if (m_iProgress2 != -1 && p)`, which the line
    table contradicts (`cmp r4, #0` at the condition's first column): `// FAKEMATCH`, cleanup issue #1000.

## Learned

- The debug compiler (`cc-debug.sh`) answers "which pass" questions quickly (2 s per print-after-all on this unit,
  no wine): for `CTaskSimpleDie::ProcessPed` the two bit tests (`bIsInWater`, `bCoorsFrozenByScript`) are folded by
  the SimplifyCFG right after the first InstCombine (FoldBranchToCommonDest, one bonus `and`), and
  `-mllvm -bonus-inst-threshold=0` gives the original's two tests. So the original never folded them, but no source
  shape tried says why (`GetUsesCollision()` is the DWARF's inline at line 413, now in the draft; `== true` forms of
  the `||` chain don't change it). IR surgery that splits the merged test again in the final IR doesn't help: the
  codegen pipeline's own SimplifyCFG folds it back.
- `CTaskComplexUseSequence::CreateFirstSubTask`: with `p` written second, its test block has no bonus instructions
  and FoldBranchToCommonDest folds it into the `m_iProgress2` test (one `or`), so Value Propagation never sees a
  `p == NULL` edge to the `return NULL` block. GVN PRE gives the loads it inserts no debug location
  (`build/clang-r15c-src/llvm/lib/Transforms/Scalar/GVN.cpp`, "We do not propagate the old load's debug location"),
  which would explain a load with no row of its own; **unconfirmed** for this function.

## Next

- TaskBasic: `CTaskComplexSunbathe::CreateSubTask` (756 bytes, a switch; its locals and inlines are in
  `tools/locals.py`), then `CreateFirstSubTask` (inlines `CreateSubTask(428)`; notes at its TODO) and
  `CreateNextSubTask`, which should also fix the constructor's strings; `CTaskSimpleDie::ProcessPed`; the other
  undrafted functions (`CTaskSimpleDead::ProcessPed`, `SitIdle::ProcessPed`, `UseAttractor::CreateFirstSubTask`,
  `PlayerOnFire::ProcessPed`).
