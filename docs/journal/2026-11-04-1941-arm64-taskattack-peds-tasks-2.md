# arm64 for TaskAttack and a Peds/Tasks second pass (wave 6)

## Done

Code shapes from the arm64 line table (statement order, columns) and DWARF (locals, inlined calls), each checked on
both architectures (armv7 `make` and `make ARCH=arm64` identical; TaskAttack.o stays 400/400 on armv7).

- **TaskAttack.cpp (#1889): 382/411 to 407/411 on arm64.**
  - Constructors (and the `Clone`s and `CreateSubTask`s that inline them): `CTaskComplexKillPedOnFoot` sets its four
    flags in the initializer list (lines 5128-5131, column 1, before the `{` on 5132; bit-fields are stored first, by
    declaration order) and lists `m_nDuration` second (line 5123); `CTaskSimpleGangDriveBy` assigns `m_pAnim` (7788)
    before `m_nRequiredAnim` (7789), `m_pWeaponInfo` last; `CTaskSimpleGunControl` has `m_pTargetEntity(NULL)` in the
    initializer list (line 3586) and assigns `m_bIsFinished` and `m_pTargetEntity` in the body (3590, 3591)
    (`docs/symptoms/arm64-null-mem-initializer-keeps-the-store-early.md`).
  - `CTaskSimpleUseGun::SetMoveAnim`: `fMoveLength` (the `Abs`es, line 3077) before `fRealMoveLength` (3078).
  - `CTaskSimpleFightingControl::CalcMoveCommand`: an early `return -1` for no target (everything else is one level
    shallower in the columns), the last test in an `else { if ... }` (line 2143 is an `if(`, column 6).
  - `CTaskSimpleBeHitWhileMoving::StartAnim`: `CTimer::GetTimeInMilliseconds() + ...` first in the three timer sums
    (column 34/35 is the call, the first `+` follows it)
    (`docs/symptoms/arm64-hoisted-timer-load-shows-operand-order.md`).
  - `CTaskComplexKillPedOnFoot::ControlSubTask`: both room-to-leave-car checks test the result first and set the timer
    after (the inlined `CTaskTimer::Set` is on 5657/5804, the test on 5652/5800).
  - `CTaskSimpleGangDriveBy::ProcessPed`: `m_pAnim->GetAnimId()` before `m_nRequiredAnim` in its three compares (the
    anim id is loaded first).
- **TaskCollisionResponse.o links on arm64 (#1894)**: `CTaskComplexWalkRoundObject::CreateFirstSubTask` takes the
  DWARF's `iDuration` (line 2323, an `if`/`else`), `dot` (line 2338, `pPed->GetMatrix()`, the DWARF's inlined
  `CPhysical::GetMatrix`, computed before `mindist`), and its names (`distToClosestSide`, `vecToFirst`, `l`,
  `mindist`). Row dropped from `config/nonmatching-arm64.csv`.

## Left

- TaskAttack (4 functions):
  - `CTaskSimpleGangDriveBy::ManageAnim`: the null `m_pAnim` path of `if (m_nRequiredAnim != ANIM_STD_NUM || m_pAnim)`
    goes to the shared `mov w0, wzr` block in ours; the original's edge has a block of its own, which
    AArch64RedundantCopyElimination empties (x0 is known zero after the `cbnz x0`), so it branches to the epilogue
    (**unconfirmed** reading). A `bool bReturn = false; if (...) bReturn = true; return bReturn;` ending matches both
    builds, but the DWARF has no such local (not applied); `return a && b && c;` and an `else return false;` don't.
  - `CTaskSimpleUseGun::ProcessPed`: the inlined `pPed->GetUp()` (line 2706) leaves y and z in each other's registers
    (`ldp s2, s0` against `ldp s2, s1`): register allocation only; `GetUp` written as `if`/`return` or with a cast
    doesn't change it.
  - `CTaskSimpleFight::ChooseAttackPlayer`: `m_nComboSet >= MCOMBO_UNARMED_1 ? ...nFlags : 0` and `else nChosenMove =
    m_nCurrentMove < nMaxMove ? m_nCurrentMove + 1 : -1;` together align every instruction (line 1559's `csinc`), but
    the loop then loads 1000.0 and -1000.0 in the other order and swaps two moves (the `fBestHeading`/
    `fBestHeadingDiff` phis); neither change applied, as neither matches alone and the second puts lines 1558/1559 on
    one line. `tools/m2rorder.py` only finds orders that need several more quick-path allocas.
  - `CTaskSimpleGangDriveBy::FireGun` (8 bytes longer): the original tests `fSideFrac` (line 8560) before computing
    `fOffset` (8558) and does `vec + fOffset * vecShot` in the branch; ours loads `vecOffset` as a pair and keeps the
    shared tail.
- `TaskAnims.cpp` (#1893, the maintainer's claim since 19:39, not changed here): `CTaskSimplePlayHandSignalAnim::
  StartAnim` matches with the DWARF's locals at each `AddAnimation`: `CAnimBlendStaticAssociation *pBlendStaticAssoc =
  CAnimManager::GetAnimAssociation(...); CAnimBlendHierarchy *pBlendHier = pBlendStaticAssoc->GetAnimHierarchy();`
  (lines 698/699), then `AddAnimation(..., pBlendHier, 0)`: 77/77 on both builds, and the unit links.
- Not reached: the other second-pass issues (#1840, #1878, #1879, #1883, #1884, #1897, #1899, #1900, #1903, #1907).
