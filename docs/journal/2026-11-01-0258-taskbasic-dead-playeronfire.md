# TaskBasic: CTaskSimpleDead::ProcessPed and PlayerOnFire match (chunk #166)

## Done

- `wip/Code/Task/TaskBasic.cpp`: 684/696 → 686/697 matching functions (funcdiff on the draft, Windows `clang.exe`;
  the eight `Serialize` copies in the count aren't this unit's), on top of #1010 (merged).
  - `CTaskSimpleDead::ProcessPed` (1280 bytes) drafted from the binary; it matched first time once the loop body
    declared `CEntity *pNearbyEntity = ppNearbyEntities[i];` (`tools/dwcmp.py` listed it as missing; `tools/locals.py`
    doesn't show it because it isn't in a block of its own). The slope block clamps with
    `MIN(MAX(x, -1.0f), 1.0f)` before `CMaths::ASin`; the blood pool radius is `(TimeSinceDeath - 2000) * 0.00015f`
    up to `5000 * 0.00015f` (0.75000006); nearby peds within it get `m_nTimeOfDeath = 200` (that's the DWARF's name
    for 0x758) and `bDoBloodyFootprints`; the static shadow's id is `(u_native)this + 17`.
  - `CTaskSimplePlayerOnFire::ProcessPed`: the damage response lives in an `else { ... }` scope after the FireProof
    `return false`, and the damage-event arm ends with `return false;` (new symptom file
    `docs/symptoms/return-zero-set-after-a-call-from-a-scope-end.md`).
- `CTaskSimpleWaitUntilAreaCodesMatch::ProcessPed` still differs only in its tail call's distance: it depends on
  `CTaskSimpleDie::ProcessPed`'s 4 extra bytes (it matched in a probe where another function between them was 4
  bytes smaller).

## Learned

- Columns in `CTaskSimpleDead::ProcessPed` follow tab indentation with mixed `if(`/`if (` styles and a few `this->`:
  `if(!this->m_bHasDrowned && !pPed->m_pGroundPhysical && !bTargetedByPlayer)` (the cheap register test is moved
  before the load), `else if(pPed->GetUsesCollision() && !m_bHasDrowned && pPed->GetIsStanding() &&
  pPed->m_pGroundPhysical == NULL)`.
- `CTaskSimpleDie::ProcessPed`: an `or i1` of the two bit tests left until ISel (IR surgery) still comes out as one
  `tst`: SelectionDAGBuilder doesn't split `x != 0 || y != 0`, so the original reached ISel with two branches, and
  every SimplifyCFG (the codegen one included) left them alone. What blocked the fold is still unknown; the draft's
  first comment lists what was tried.

## Next

- `CTaskSimpleDie::ProcessPed`, then move the unit to `src/` (Die is 4 bytes larger, so it can't go to
  `config/nonmatching.csv`).
