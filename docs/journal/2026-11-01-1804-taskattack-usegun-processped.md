# 2026-11-01: TaskAttack, CTaskSimpleUseGun::ProcessPed and three near-misses (chunk #165)

**Done:** drafted the last undrafted function of `wip/Code/Task/TaskAttack.cpp`, `CTaskSimpleUseGun::ProcessPed`
(2916 bytes, source lines 2306-2750), from the binary; it matches. `CTaskSimpleStealthKill::MakeAbortable` and
`CTaskComplexKillPedGroupOnFoot::ComputeNearestLivingGroupPed` match too. The unit goes from 374/397 to 377/398
matching functions (65,840 to 69,252 bytes). `CTaskSimpleUseGun` is now a friend of `CTaskSimpleFight` (its
`ProcessPed` strikes with a temporary `CTaskSimpleFight` whose `m_pAnim` it sets).

**Learned:**

- ProcessPed's shape came from the columns: `if (` vs `if(` both occur in this function, so depth needs a known
  statement (an assignment's `=` column) near each test. The blocked-arm test is
  `(bIsDucking && bDuckRightArmBlocked) || (!bIsDucking && bRightArmBlocked && !AIMWITHARM)` with a nested
  `if (m_nLastCommand!=GCOMMAND_PISTOLWHIP && (m_nNextCommand!=GCOMMAND_PISTOLWHIP || m_pAnim))` setting the
  `bPositionBlocked` local (DWARF line 2395), then `if (bPositionBlocked == true && (m_pAnim != NULL || ...))`
  (columns 34 and 69 fit only that spelling).
- Logic from the binary: the continuous-fire burst counter is `if (m_nLastCommand == GCOMMAND_FIREBURST &&
  m_nBurstShots > 0) m_nBurstShots -= 1; else m_nBurstShots = 0;` (a `strh` of 0 on the else path, shared with the
  decrement's tail); the end-of-loop `AIM` case stores `m_nLastCommand = GCOMMAND_AIM` as a constant (merged with
  `m_nNextCommand = 0` into one `strh`); `m_nBurstShots -= 1` (not `--`) gives the original's `uxth`/`add 0xffff`.
- The heading limits are `DEGTORAD(115.0f) - targetDead * DEGTORAD(40.0f)` with `DEGTORAD(x) ((x) * PI / 180.0f)`:
  the literal `0.6981317f` is one ulp off (`float-constant-folded-in-the-other-precision.md`'s kind of miss).
- `CVector vecTempTarget, vecTempStart;` (that order) shares vecTempTarget's slot with the strike task's
  temporary `CTaskSimpleFight`, as in the original (`stack-slots-shared-by-same-line-declaration-order.md`).
- The reload test only gives the original's compare order (5, then 4) and shared `SetBlendDelta` when written before
  the pistol-whip test, which the line table contradicts: FAKEMATCH, cleanup #1129.
- An `&&` chain's register-only test is hoisted above an earlier test that loads; writing the loading test earlier
  in the source fixed two functions (`docs/symptoms/and-chain-register-test-hoisted-above-a-load-test.md`).
- `CTaskSimpleFight::ProcessPed` uses `pPed->m_vecMoveSpeed * CTimer::GetTimeStep()` (the DWARF's inlined
  `operator*(const CVector &, float)`); its register rotation is still there (the greedy allocator queues
  `m_nComboSet` after the block path's values, see its `// TODO:`). `FightStrike`'s extra 12 bytes are spill slots
  (ours keeps `&vec` and `&vec.y` live across the hit loop; the original loads `vec` with one `ldm`).

**Next:** `CTaskSimpleFight::ProcessPed`'s allocation order, `FightStrike`'s spills, the block-layout `// TODO:`s;
`CTaskSimpleUseGun::ClearAnim` and the tail-call ones follow once the unit's layout is complete.
