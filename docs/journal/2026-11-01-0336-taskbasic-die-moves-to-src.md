# TaskBasic: CTaskSimpleDie::ProcessPed matches, the unit moves to src/ (chunk #166)

## Done

- `CTaskSimpleDie::ProcessPed` matches (212 → 208 bytes) and with it
  `CTaskSimpleWaitUntilAreaCodesMatch::ProcessPed` (its tail call's distance), so `Code/Task/TaskBasic.cpp` moved
  from `wip/` to `src/` and `make` is identical. Stacked on #1018.
  - The condition is `bIsInWater || !pPed->GetUsesCollision() || bCoorsFrozenByScript || (pPed->GetIsStanding() &&
    (pPed->m_pGroundPhysical == NULL || pPed->IsPlayer() || ...bInfiniteMass))`. The line table had it: line 413's
    `||`s sit at columns 3 and 32 with 25 characters between them, exactly `!pPed->GetUsesCollision()`; the binary
    tests the frozen bit before the collision flag because SimplifyCFG folds that later operand into the collision
    test's block (`and i1`, bit test first) and ISel splits it again. Extended
    `docs/symptoms/inline-bool-call-first-in-an-or-gives-ands.md` (the same mechanism, with its `ldr; ands; beq`).
  - Moving to `src/` needed: the `const` statics the draft only declared (`ms_iStandStillTime`, SitDownThenIdle's
    `ms_iDuration`, `ms_iUseAttractorAloneTime`, OnFire's `ms_iMaxFleeTime`/`ms_fSafeDistance`/`ms_fHealthRate`,
    values from the piece's `.rodata`), each before its class's first function; `ms_iActiveSequence = -1` (`.data`);
    `ms_entries` defined before `CScriptedBrainTaskStore::SetTask` (its array destructor's `$t` mapping symbol
    number says where); `CTaskComplexOnFire::CreateNextSubTask` with the DWARF's local `pNextSubTask` and a case
    calling `CreateSubTask(TASK_FINISHED)` (the original emits `CreateSubTask` before `CreateFirstSubTask`; which
    cases the switch had is unconfirmed).
  - DWARF names: the IK look-at constructor's local is `dir`, SitDownThenIdle's destructor has `blockIndex`.
  - FAKEMATCH (cleanup #1021): the original's `__cxx_global_array_dtor.16` needs one more uniquely named global
    before `ms_entries`; a guessed `"Clone"` for the ignored `idString` in `CTaskSimpleIKChain::Clone` gives it.

## Learned

- After the move, compare mapping-symbol numbers (`$t.N`/`$d.N`, one counter per object in emission order) between
  `build/cc/<unit>.o` and the piece for the entries both have: a shifted number points at a function or static
  initializer emitted at another place in the module.

## Next

- Chunk #166 is done once #1018 and this merge. Other DWARF local-name differences `tools/dwcmp.py` lists for the
  unit (e.g. `pTask` vs `pClone` in the IK clones, `iRandom`/`iMoney` in `CTaskComplexUseAttractor::CreateNextSubTask`)
  are left as they are: same code.
