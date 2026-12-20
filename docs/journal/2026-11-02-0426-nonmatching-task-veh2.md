# 2026-11-02: nonmatching sweep of Code/Task, Code/Vehicles and Code/Peds, second pass

Continues `2026-11-02-0340-nonmatching-task-veh.md`. TaskCar.cpp, TaskAnims.cpp, formation.cpp, handlingMgr.cpp and
PlayerPed.cpp were left alone (still open in #1281), so `CTaskComplexEnterCarAsPassengerWait::CreateFirstSubTask`
wasn't tried.

**Done**

- `CTaskComplexFollowPedFootsteps::ControlSubTask` (TaskSeekEntity.cpp) matches and leaves `config/nonmatching.csv`:
  the route test is `if (m_PointRoute->GetSize()) { ...; Add(pos); } else Add(pos);` (the original's jump-threaded
  `Add` for an empty route carries the last `Add`'s call line, 1170; new symptom
  `sunk-call-line-names-the-first-written-copy.md`), and `newTaskType` starts as `TASK_NONE` (its location list
  starts with `=200`). Same unit, DWARF only: `CreateFirstSubTask` gets its `d2` local, `CreateSubTask`'s locals take
  the DWARF's names (`p`, `seek_radius`, `pos`).
- `CTaskSimplePlayerOnFoot::ProcessPlayerWeapon` (TaskPlayer.cpp): the getters dwcmp listed (`GetWeaponLockOnTarget`,
  `GetTaskSecondaryAttack`, `GetWeaponType`, `GetWeaponState`, `GetWeaponFireType`; line 198/206's columns say both
  lock-on `if`s use the getter), the rocket launcher's `int8 nCommand = 2;` then `if (reloading) nCommand = 1;`
  (location list `=2 =1`), and `static const bool FORCE_CROUCH_RELOAD_ANIMS` (no location, at function scope).
  `tools/dwcmp.py --loclists --frame` is clean; the code is unchanged (block placement, still in the csv).
- `CPlane::PreRender` (Planes.cpp): the six `SKIRT_*` constants are function-local statics (no location in the
  original). Code unchanged.
- `CPedGroupMembership::IsFollower` (PedGroup.cpp): the unused `bool b;` and a function-scope `int i;` the DWARF
  lists; clears the `inlined-missing IsFollower.b` entries of `ComputeResponseLeaderEnteredCar`, `AddFollower` and
  `SetLeader`. Code unchanged.

**Learned**

- An IR round trip (`-S -emit-llvm`, then compiling the `.ll` with `-Xclang -disable-llvm-passes`) doesn't reproduce
  `CPlane::PreRender`'s registers even with `-mllvm -preserve-ll-uselistorder`, so phi-order surgery on the printed IR
  can't be checked byte for byte there.
- Statement order inside a switch's cases doesn't move phi copies: all 720 orders of `CPlane::PreRender`'s 553 and
  592 cases give the same code (the phis come from mem2reg's alloca order, `tools/m2rorder.py`).
- `CGroupEventHandler::ComputeResponseLeaderExitedCar`: `AnimGroup - 15 <= 1u` gets the original's i32 range test
  (no `uxtb`) but hoists the `CTaskSimpleNone` vtable addresses as the switch form does; nine `&&`/`||` spellings keep
  the `uxtb`. The original's columns (load 1932:11, compare 1932:71) don't fit any spelling tried.
- `CBike::SetupSuspensionLines`: the original's front cases (0 and 1) meet in a block with a phi of the +-0.25 before
  the final merge (case 0 sets `s2` and falls into case 1's block); removing the default or emptying it changes
  nothing (idiff 0.959).

**Next** (what's left in this subset, most promising first)

1. `CTaskComplexFollowPedFootsteps::CreateNextSubTask`: the original hoists the vtable load in the SEEK_ENTITY case
   and branches to the shared STAND_STILL tail; a shared `return CreateSubTask(STAND_STILL)` after the switch gets
   the branch (188 bytes) but not the hoist. The `if (m_pTargetPed == NULL)` test's columns (975:6 load, 975:5
   compare) say `if(!m_pTargetPed)`.
2. `CTaskComplexEnterCarAsPassengerWait::CreateFirstSubTask` once #1281 merges (the previous entry's lead).
3. `CPlane::PreRender`: phi copy order in the landing-gear switch; `pModelInfo` has a location (r9) in the original
   and none in ours, the only DWARF difference left: find what keeps its `dbg.value`.
4. `CTaskSimplePlayerOnFoot::ProcessPlayerWeapon`: block frequencies only, DWARF clean.
5. `CBike::SetupSuspensionLines` (front cases' two-level phi), `CGroupEventHandler::ComputeResponseLeaderExitedCar`
   (i32 range test), `ComputeResponseLeaderEnteredCar` (loop-simplify).
6. Register allocation or block-frequency ties with clean DWARF: `CTaskComplexWanderStandard::LookForChatPartners`,
   `CTaskSimpleFight::ProcessPed`, `CTaskSimpleGangDriveBy::ProcessPed`, `CPed::PositionAnyPedOutOfCollision`,
   `CPlane::ProcessFlyingCarStuff`, `CBoat::BlowUpCar`; far: `CTaskSimpleClimb::ScanToGrabSectorList` (#1153),
   `CMonsterTruck::ProcessEntityCollision`, `CPedGeometryAnalyser::GetIsLineOfSightClear`.
