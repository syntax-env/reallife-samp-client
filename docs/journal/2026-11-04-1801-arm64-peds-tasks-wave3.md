# arm64 for Peds and Tasks, wave 3

## Done

Code shapes from the arm64 DWARF (locals, inlined calls, `DW_AT_const_value`) and line table (statement order,
columns), each checked on both architectures (armv7 `make` and `make ARCH=arm64` identical).

- **Now link on arm64** (rows dropped from `config/nonmatching-arm64.csv`): `Population.o`, `TaskBasic.o`,
  `TaskEmergencyServices.o`, `TaskPartner.o`, `TaskSeekEntity.o`, `TaskThreatResponse.o`.
- Population: operand order from the columns (`CGame::currArea != ...`, `NumRandomCars >= Zone * Mult`,
  `MIN(MaxNumberOfPedsInUse, m_NumOther_Peds)`, `ms_nTotalCivPeds + ms_nTotalGangPeds`), and `AddPed`'s mayhem
  search with the DWARF's function-scope locals (`pTestPed`, `i`, `dir`, `dist` declared before the loop).
- TaskBasic: IK constructors store `m_pIKChain` first; `MonitorMainGroupTask` rebuilt from its locals
  (`pReturnTask`, `pGroupIntelligence`, `pTask`) and lines (null test first, nested `if`s);
  `CTaskComplexUseGoggles::CreateFirstSubTask` tests for no goggles first: the arm64 string pool has `"GogglesOn"`
  before `"GogglesOff"` (literals are pooled in first-use order), which was the unit's last `.rodata` difference.
- TaskPartner: constructor stores `m_state` before `m_abortTask`; `CreateNextSubTask`'s leader path sets the state and
  returns in its own block. TaskSeekEntity: `d2` is the bound radius squared (line 336), `diff2` the distance.
  TaskThreatResponse: `f2` is `MagnitudeSqr()` (line 654). TaskEmergencyServices: `SetUsesCollision` before
  `SetIsStanding`/`SetMoveSpeed`, the heli constructor assigns `m_pHeli` in the body after the flag, current heading
  before desired.
- Closer, not linking: PlayerPed 110/111 (`SetupPlayerPed` has no `pPlayer` local; sprint multiplier first; the
  constructor's `m_nMaxHealth = ...; m_nHealth = m_nMaxHealth;`), TaskSecondary (`AddTaskSecondary`/`GetTaskSecondary`
  accessors and the DWARF's `bReturn`), TaskCarUtils (`IsRoomForPedToLeaveCar`: `bReturnValue` is `const 1`;
  `IsCarSlowJackRequired` gets the DWARF's `b` local, still a tail-duplication difference), TaskCarAccessories
  (`0.9f * m_vecMoveSpeed` then `z += -0.1f`), PedGeometryAnalyser 37/40, TaskJumpFall (`CTaskSimpleLand`'s bitfields
  in the initializer list: their lines have column 2), TaskGangs (`CTaskComplexStareAtPed` constructor).

## Learned

- A DWARF local with `DW_AT_const_value` (`bReturnValue = const 1`, `bReturn = const 0`) is never assigned again: the
  source returns it on one path and a literal on the other.
- `a = b = f();` stores `b` first; arm64 keeps the order, so the original's two statements show
  (`docs/symptoms/arm64-chained-assignment-store-order.md`).
- Mem-initializers carry the column of the member name (2 with one tab), body assignments the `=`'s column: that tells
  bitfields set in the initializer list from body assignments.

## Left

- `CTaskSimpleDuck::Clone` and `CTaskSimpleDuckWhileShotsWhizzing::Clone` (TaskSecondary): the out-of-line constructor
  matches, but inlined into `Clone` the store merge of the four bools with `m_vecMoveCommand` differs (ours merges
  `x`/`y` into an unaligned 8-byte store). Its `y` store has the original's line `Vector2D.h:82`: the original's
  `CVector2D(float, float)` is probably defined after the class (**unconfirmed**; Maths header, not changed here).
- `CPed::KillPedWithCar` (PedFight): the original hoists `0.1f * GetRight()` out of both bonnet branches (plain `fmul`
  then `fadd`/`fsub`); ours keeps contracted `fmadd`/`fmsub` in each branch: `isProfitableToHoist` refuses an `fmul`
  whose one user is an `fadd`, so the original's IR differs there. `SetPedAtomicVisibilityCB` tests `pData` as 32-bit.
- PlayerPed `KeepAreaAroundPlayerClear` (registers only), TaskCarUtils `CTaskUtilityLineUpPedWithCar::ProcessPed`
  (lines 2450-2460 don't nest as ours do) and `IsCarSlowJackRequired`, TaskCarAccessories
  `CTaskComplexGoToCarDoorAndStandStill::ControlSubTask`, PedGeometryAnalyser `IsWanderPathClear`,
  `ComputeEntityBoundingBoxCornersUncached`, `ComputeRouteRoundEntityBoundingBox`, and the bigger units (EventHandler,
  Ped, TaskAttack, TaskCar, TaskGoTo, TaskPlayer, the rest of TaskJumpFall and TaskGangs).
