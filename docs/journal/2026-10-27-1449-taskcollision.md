# Code/Task/TaskCollisionResponse.cpp (#170)

## Done

- `wip/Code/Task/TaskCollisionResponse.cpp`: every class of the unit drafted except four large functions
  (`CTaskSimpleKillPedWithCar::ProcessPed`, `CTaskComplexWalkRoundCar::ComputeRouteRoundBigCar`,
  `CTaskComplexWalkRoundBuildingAttempt::ComputeRoute` and `ComputeCrapRoute`). `make report` counts 143 of the
  unit's 165 functions (12,424 of 22,050 bytes). The file's first comment lists what's left.
- `src/Code/Task/TaskCollisionResponse.h`: inline `Clone`, `GetTaskType` and `Serialize` for all fifteen tasks (all
  match), the kill and hurt tasks' inline `MakeAbortable`, `WillKillPed`, `CTaskComplexDiveFromAttachedEntityAndGetUp`'s
  inline constructor and destructor. `CTaskComplexEvasiveDiveAndGetUp::CreateSubTask` is protected: the DWARF says
  private, but the derived dive task calls it. Four friend declarations (not in the DWARF) let the complex tasks use the
  simple tasks' private constructors.
- `src/Code/Task/TaskAnims.h`: `CTaskSimpleHitWall` and `CTaskSimpleHitFromBehind` get inline constructors (the
  original has no out-of-line copies).

## Learned

- Two-case switches compare in the reverse of the source's case order: the original's compare order is reproduced by
  writing the cases backwards (`CreateSubTask`/`CreateNextSubTask` of the evasive step, cower, move-back-and-jump and
  walk-round-object tasks).
- Two adjacent member stores (the anim callbacks' `m_pAnim = NULL` / `m_bIsFinished = true`) come out in reverse
  source order too.
- `Serialize` with a vehicle reference saves the slot in both branches of `if (vehicle)`, not through a `?:`; a `const
  int` member is copied to a local first (`CTaskComplexWalkRoundFire`).
- Thresholds chosen with `IsPlayer() ? a : b` must be computed into a local before the member is read
  (`HitKillsPed`, `HitHurtsPed`).
- `CTaskComplexWalkRoundBuildingAttempt::CreateSubTask` returns each constructor's result directly in the original;
  ours merges the returns into one exit and comes out 24 bytes larger, which also keeps it from being inlined into
  `CreateNextSubTask`.

## Next

- Draft the four missing functions; `KillPedWithCar::ProcessPed` has its DWARF locals and line numbers.
- Find why `BuildingAttempt::CreateSubTask` doesn't return the constructors' results directly.
