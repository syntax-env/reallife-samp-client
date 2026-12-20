# 2026-11-01: TaskAttack pass 4, eight more functions from the line table (chunk #165)

**Done:** `wip/Code/Task/TaskAttack.cpp` goes from 377/398 to 383/398 matching functions (69,252 to 72,984 bytes).
Seven more match (`DestroyCarMelee::CreateFirstSubTask`, which matched through its tail call's padding, now differs
by that offset as the layout moved, until the unit is complete): `CTaskSimpleFightingControl::
ProcessPed`, `CTaskComplexKillPedOnFoot::CreateFirstSubTask`, `CTaskComplexDestroyCarArmed::ControlSubTask`,
`CTaskSimpleUseGun::StartAnim`, `CTaskComplexDestroyCar::CreateFirstSubTask` (and with it `ControlSubTask`, whose
loop was fixed first), `CTaskSimpleFight::SetPlayerMoveAnim`. `CTaskComplexKillPedOnFoot::CreateNextSubTask` only
differs by its tail call's offset now (as `ClearAnim`, `DestroyCarMelee::CreateFirstSubTask` and
`KillPedOnFootArmed::ControlSubTask`). `CTaskSimpleGangDriveBy::ProcessPed` went from 12 to 4 bytes short. The unit
stays in `wip/` (15 functions left, so no move to `src/` yet).

**Learned (all from `tools/lines.py --cols` and the DWARF):**

- FightingControl: the attack branch comes first (`else if (m_nNextAttackTime <= now)`, line 2011 then 2014), and the
  two block branches are `else if`s at depth 1, not nested in the time test: same logic, and the shared BLOCK tail's
  `mov`/`str` order follows.
- KillPedOnFoot's two pistol tests: the columns fit `(m_pTargetPed->m_pGroundPhysical != NULL) &&
  m_pTargetPed->m_pGroundPhysical != pPed->m_pGroundPhysical && fDistanceToTarget < 5.0f` exactly (the distance test
  last, though the original's code tests it second); in `CreateNextSubTask` `pPlayerPed` is tested after the
  `NoPolice() || (...)` group, not inside it (the draft's ternary is gone).
- DestroyCarArmed: `m_fDistanceToTarget < m_fDistanceToAttackPoint || m_fDistanceToTarget < m_fAttackRange` (column
  31 is the attack point's load).
- UseGun::StartAnim: the crouch tests are `if`/`else` with a `BlendAnimation` call in each arm (depth 4, the sunk
  call keeps one arm's line, the merged store has none), and the `NONE`/`END_*` cases are two copies after the last
  case (`case-body-written-twice-tail-merged-after-placement.md`).
- DestroyCar::CreateFirstSubTask: the MELEE/ARMED calls pass `NULL` for `pPed`, which keeps SimplifyCFG from sinking
  the three `CreateSubTask` calls into one and lets each inline
  (`calls-differing-in-two-arguments-stay-separate-and-inline.md`); `CreateSubTask` has the DWARF's `pSubTask` local.
- DestroyCar::ControlSubTask: the search loop calls `SetCurrentWeapon(i)` inside the loop and reads `m_nAmmoTotal`
  directly (`found-action-inside-the-search-loop-sets-unrolled-compare-polarity.md`).
- SetPlayerMoveAnim: the blend-out branch is an early return first in the source, ending
  `m_nComboSet = MCOMBO_IDLE; m_nLastCommand = m_nNextCommand = MCOMMAND_IDLE; return;`
  (`chained-assignment-in-an-early-return-merges-with-the-end-store.md`).
- GangDriveBy: the timer update is `if (m_nAttackTimer < 0) random; else -= elapsed;` (lines 8082-8085) and the burst
  decrement `-= 1` (`add 0xff`).
- No byte change, but per the DWARF/line table: GetAvailableComboSet's `blockIndex`/`pAnimBlock` at function scope;
  SeekCoverUntilTargetDead's body inside `if (m_pTargetPed && m_pCoverPed)` with one `return NULL` at the end;
  FightHitObj's `fShootForce` select written `!bPoolBallPhysics ? -0.5f : -0.1f` (its operand order now matches).

**Tried, not solved:** `ChooseAttackAI` (block placement: the `& 2` test is a tie, the original's `and` is on the
unextended flags), `BeHitWhileMoving::StartAnim` (switch compare order 1, 3, 2: the case-2 block must follow the
switch block, no case order or bool shape found), `SeekCover::CreateFirstSubTask` and `KillPedOnFootArmed::
CreateSubTask` (register assignment), `GetAvailableComboSet`, `BeHitWhileBlocking` (the `0.3f` dot test is
evaluated after the switch, three times, in the original), `FightHitObj` (ours keeps `&m_WeaponSlots` in a register;
line 1236 is its own `if (m_nCollisionDamageEffect >= 200)` before an `else if`).

**Next:** the 15 left (see each `// TODO:`/`// NONMATCHING:`), then the globals the first comment lists, then the
move to `src/`.
