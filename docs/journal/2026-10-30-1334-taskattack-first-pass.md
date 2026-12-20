# TaskAttack.cpp first pass (chunk #165)

## Done

- Drafted `Code/Task/TaskAttack.cpp` from scratch as `wip/Code/Task/TaskAttack.cpp`: 249 of 284 functions match
  (41,702 of 73,936 bytes, `make report`). The draft's first comment lists the 12 functions not drafted yet and
  where the drafted ones that don't match differ (`// TODO:` / `// NONMATCHING:` above each).
- The session split the unit by class across five helper agents (each working in a private copy of `src/` and a
  part file) and merged their parts in source order; worth repeating for big units, with every class's header
  section owned by one helper.
- `TaskAttack.h`: inline `Clone`, `GetTaskType` and `Serialize` bodies for all classes, inline setters the DWARF
  keeps there (`SetShotFiredByPlayerFlag`, `SetAttackOffset`, `CTaskSimpleSetCharIgnoreWeaponRangeFlag`'s
  members), and the pool/serialize helper declarations.
- Shared headers, inline bodies the original has (no out-of-line definitions anywhere in `src/` or `wip/`):
  `CEntitySeekPosCalculatorRadiusAngleOffset`'s
  constructors (TaskSeekEntity.h), `CTaskSimpleDuck::StopAimGun`/`StopFireGun` (TaskSecondary.h),
  `CLoadMonitor::GetProcLevel` (LoadMonitor.h).
- FAKEMATCH: two in `CTaskSimpleGangDriveBy` (#728).

## Learned

- `MakeAbortable`s in this unit test `pEvent->GetEventPriority()` (vtable slot 3), not the event type.
- A `switch` storing `constant + value` per case becomes a linear map unless written as an if/else chain
  (`CTaskSimpleBeHit::StartAnim`); identical bodies for adjacent case values must be written per case to keep
  separate compares (`CTaskComplexDestroyCar::CreateNextSubTask`); a member loaded before `operator new` means an
  if/else with one `new` per arm (`CTaskComplexReactToAttack::CreateSubTask`, KillPedOnFoot's pause case). Symptom
  files in `docs/symptoms/`.
- Several callees are called with `this` or `pPed` left unset (dead-argument elimination): those callers only
  match once the callee is defined in the same file (`GetCoverPed`, `CreateSubTask`s, `RemoveStanceAnims`).
- Don't put `inline` on the `CreateSubTask`s defsites calls inline: they become COMDAT and the tail calls `b.w`.
- Function order is the order of first reference, so the source order of calls inside a function decides where
  callees defined later land (Melee's `CalculateSearchPositionAndRanges` before `CreateSubTask`).

## Next

- The undrafted functions (Fight's ProcessPed/StartAnim/FightStrike/FightHitPed/FindTargetOnGround/
  ChooseAttackPlayer, UseGun's ProcessPed/AimGun, GunControl's ProcessPed, ReactToAttack's CreateFirstSubTask,
  Armed's CreateNextSubTask/ControlSubTask), then the near misses; then the unit's data (globals in the first
  comment) before it can move to `src/`.
