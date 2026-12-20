# 2026-10-30: TaskEmergencyServices.cpp from source (#172)

## Done

- `Code/Task/TaskEmergencyServices.cpp` builds from `src/`: all of its functions match (the eight classes' constructors,
  destructors, sub-task functions, `MakeAbortable`s, and the weak `Clone`/`GetTaskType`/`Serialize` copies), and
  `make` is byte-identical. Nothing in `config/nonmatching.csv`, no FAKEMATCH.
- `TaskEmergencyServices.h` is now complete: every in-class body the DWARF puts there (`Clone`, `GetTaskType`,
  `Serialize`, SwatRope's `IsInterruptable`/`AbortUrgently`), friends for the private constructors the other classes
  use.
- Other headers, inline as the DWARF has them: `CTaskComplexWanderMedic`'s virtuals (TaskGoTo.h; its weak copies are
  in this unit), `CTaskComplexGoToPointAndStandStill::GetMoveState`/`SetMoveState` (TaskGoTo.h:436-437 in the
  DWARF), and `CTaskSimpleAbseil`'s constructor (TaskAnims.h:414).
- Drafted by the main session (GiveCPR, TreatAccident, WaterCannon, ExtinguishFireOnFoot) and two helper agents
  (MedicTreatInjuredPed; PresentIDToCop, DriveFireTruck, UseSwatRope); both helpers were cut off by an API limit
  before reporting, and their part files were merged and finished by the main session.

## Learned

- `CTaskComplexMedicTreatInjuredPed::CreateDealWithNextAccidentTask` leaks a task: when the current sub-task isn't a
  go-to-point it creates one with `CreateSubTask` and drops it, returning `NULL`
  (`docs/symptoms/discarded-new-task-returns-null.md`). Kept as in the original, with a comment.
- Choosing the enter-car task on `m_bIsDriver` needs an `if`/`else` with a `CreateSubTask` call per arm: a ternary of
  the two task types isn't inlined (`docs/symptoms/constant-ternary-argument-not-inlined.md`).
- The unit's `const float` statics must be defined after the first constructor (which creates the vtables'
  `.data.rel.ro`); defined at the top of the file, `.rodata` came first and two `$d` symbols in `.symtab` swapped
  (§4.10's existing row).
- `CTaskSimpleGiveCPR`'s constructor initialises its bit-fields in the initialiser list
  (`m_bFirstTime(true), m_bIsFinished(false)`); assignments in the body schedule the bit-field load differently in
  the callers that inline it.
- GiveCPR's `MakeAbortable` tests `pEvent->GetEventType()` (vtable slot 2), unlike the `GetEventPriority()` tests of
  TaskAttack's.
- Bone tags and phrase ids have no names in the DWARF and stay numbers; the bone comments in the source (head, root,
  ankles for 5, 1, 41, 51) are **unconfirmed** guesses. `STATUS_PHYSICS` in `ExtinguishFire` is the entity status 3
  (the enum's names after 2 are unconfirmed, per `Entity.h`).

## Next

- Nothing left in this chunk.
