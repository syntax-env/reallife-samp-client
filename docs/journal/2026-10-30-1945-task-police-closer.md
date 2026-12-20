# 2026-10-30: TaskPolice.cpp closer pass (#179, 90 of 92)

Closer pass on #179. The `wip/` draft went from 88 to 90 of 92 matching functions; the chunk stays open.

Done:
- `CTaskComplexKillCriminal::MakeAbortable` (384 against 396 bytes): the line table's columns put the jump tables'
  range checks on `||` operators, so the event tests are `||` chains, not switches. With the precheck as an `if` and
  the next chain as its `else if` (starting `iEvent == EVENT_DAMAGE || iEvent == EVENT_VEHICLE_DAMAGE_WEAPON`, whose
  `orr #0x20` the later test reuses), clang no longer folds the precheck into the table.
- `CTaskComplexCopInCar::CreateSubTask` (literal pool order): an empty `case TASK_FINISHED: break;` first (the
  docs/symptoms `removed-noop-cases-reorder-literal-pool` trick; the line table has an 8-line gap before the first
  case). Which label it was is **unconfirmed**: any value no other case uses gives the same code.

Left (in the draft's first comment): `CreateNextSubTask` (4 bytes, block layout) and `ControlSubTask` (84 bytes: the
original keeps pPed in a stack slot, `[sp, #0x10]`, and lays out the `bCrimTooFarAway` arms the other way). Not
attempted further this session.

Learned: `docs/symptoms/or-chain-precheck-folded-into-the-next-table.md`.
