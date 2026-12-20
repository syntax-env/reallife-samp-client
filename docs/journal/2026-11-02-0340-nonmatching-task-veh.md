# 2026-11-02: nonmatching sweep of Code/Task, Code/Vehicles and Code/Peds

**Done**

Four `config/nonmatching.csv` entries match and are gone; one object's DWARF now agrees:

- `CTaskComplexLeaveCar::CreateSubTask` (TaskCar.cpp): a `case CTaskTypes::TASK_FINISHED: pSubTask = NULL; break;`
  after the wait-to-slow-down case, where the line table has a gap (4919-4926 hold no code, every other case takes
  three lines) and the unit's other functions pass `TASK_FINISHED` to `CreateSubTask`. `removeCase` moves the pause
  case into its slot, which gives the literal pool order (§4.1).
- `CTaskSimpleRunNamedAnim::ProcessPed` (TaskAnims.cpp): `if (m_fBlendDelta > 100.0f && pAnim && ...)`. The columns
  give it: the pAnim test is 23 columns after the condition's start in both, and the magnitude's `1.0f` 4 columns
  closer, the local being `vec` (DWARF) rather than `BonePos`. The cheap `pAnim` test is speculated ahead (§4.2's
  term swap).
- `CFormation::GenerateGatherDestinations_AroundCar` (formation.cpp): the draft had left and right swapped
  (`PeopleLeft = m_nMembers / 2` at 603:36, `PeopleRight = m_nMembers - PeopleLeft` at 604:37, the first loop over
  `PeopleLeft` subtracting `CarRight * SideDist`), the col model through `CModelInfo::GetColModel(...)` on each line
  (columns 93/95 and 94/96/172 fit exactly, no `ColModel` local), an unused `CVector vOffset;` (DWARF line 599, no
  location) and `if (PeopleRight != 0)` in the second loop too (622 has 612's columns, so it's at the same depth).
  `tools/dwcmp.py` is clean.
- `cHandlingDataMgr::ConvertDataToGameUnits` (handlingMgr.cpp): `fThrust = 0`, `fDrag = 100`, `fSpeed`, then
  `while (fSpeed > 0.0f && fDrag > fThrust) { fThrust = ...; fSpeed -= 0.01; ... }`, the location lists' constants
  and the assignment's missing row said so; `uint16 nCount = 0;` unused; `MIN` for the two clamps. New symptom
  `loop-invariant-assignment-with-no-line-row.md`.
- `CPlayerPed::ProcessControl` (still in the csv): the danger counter is `if (c) c--;` then `if (c == 0) p = NULL;`
  (symptom `reload-row-on-the-decrement-line-splits-an-if.md`), and the move-state cases are default, RUN, NONE (the
  inlined `HandleSprintEnergy` copies' lines 881/884/887). Same code; only the merged return's `SetInstanceIndex`
  location still differs in dwcmp.

**Learned**

- Run `tools/dwcmp.py -v --frame` over every row of an object first: the rows that matched today were the ones whose
  DWARF disagreed (missing/extra locals, inlined calls, location lists starting at constants), and each
  disagreement pointed at the shape. Register swaps were symptoms of a wrong statement shape, not of the allocator.
- Count columns against the draft's text with the original's indentation (tabs, `if(` without a space in some
  functions, `if (` in others): the TaskAnims and formation lines were reconstructed character for character.

**Tried, no match**

- `CBike::SetupSuspensionLines`: all 120 orders of the wheel switch's four cases and default give the same code
  (idiff 0.959); case order isn't it.
- `CTaskComplexEnterCarAsPassengerWait::CreateFirstSubTask`: line 4065's columns fit
  `\telse if(m_pTargetVehicle && m_pWaitForPed)` exactly (see the comment in the source); a dozen if/else shapes
  around it keep the wait load conditional where the original loads both members with `ldrd` and tests the wait
  pointer first.
- `CTaskSimplePlayerOnFoot::ProcessPlayerWeapon`: dwcmp lists the getters the original uses (`GetWeaponLockOnTarget`
  19 times, `GetTaskSecondaryAttack` for every `GetTaskSecondary(TASK_SECONDARY_ATTACK)`, `GetWeaponType`,
  `GetWeaponState`, `GetWeaponFireType`); not applied (the difference is block frequencies, which getters don't
  change), but they're DWARF-backed cleanups.

**Next** (what's left in this subset, most promising first)

1. `CTaskComplexEnterCarAsPassengerWait::CreateFirstSubTask`: find why the original's `m_pWaitForPed` load is
   speculated (something earlier must load it, or `this` was dereferenceable there).
2. `CTaskSimplePlayerOnFoot::ProcessPlayerWeapon`: apply the getters dwcmp lists, then look at the block frequency
   difference again.
3. `CPlayerPed::ProcessControl`: block placement at line 962 only; the merged return's location (899 in the
   original, our parachute return's in ours) says the returns merge in another order.
4. `CTaskComplexWanderStandard::LookForChatPartners`, `CTaskSimpleFight::ProcessPed`,
   `CTaskSimpleGangDriveBy::ProcessPed`, `CPed::PositionAnyPedOutOfCollision`, `CPlane::ProcessFlyingCarStuff`:
   register allocation or block-frequency ties with clean DWARF.
5. `CBoat::BlowUpCar` (scheduler alias edge), `CPlane::PreRender` (phi copy order), `CBike::SetupSuspensionLines`,
   `CTaskSimpleClimb::ScanToGrabSectorList` (far, FAKEMATCH #1153).
6. `CMonsterTruck::ProcessEntityCollision` and `CPedGeometryAnalyser::GetIsLineOfSightClear` were held by another
   session.
