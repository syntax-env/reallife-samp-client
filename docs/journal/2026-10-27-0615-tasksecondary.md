# Code/Task/TaskSecondary.cpp from source

## Done

- `src/Code/Task/TaskSecondary.cpp` builds from source, every function matching (141 in our object, including the
  header inlines it emits): the shake-fist, facial, affect-secondary-behaviour, hold/pick-up/put-down entity,
  go-pick-up-entity and duck tasks, with `m_nPutDownTimer`, `MAX_GOTO_TIME`/`MAX_PICKUP_TIME` and
  `ms_nLengthOfDuck`. `make` is identical, the header check passes 545/545, `tools/vtables.py` 11/11.
- `src/Code/Task/TaskSecondary.h`: `CTaskSimpleFacial`, `CTaskSimplePickUpEntity`, `CTaskSimplePutDownEntity` and
  `CTaskSimpleDuckWhileShotsWhizzing` added; inline `Clone`/`GetTaskType`/`Serialize` for every task, the hold
  task's `GetEntityBeingHeld`/`GetIsAnimPlaying`/`GetIsFinished`, and the duck task's member functions declared.
- `src/Code/Task/TaskGoTo.h`: `CTaskComplexGoToPointAndStandStill::GetTarget` is inline (the original reads
  `m_vTarget` directly in `CTaskComplexGoPickUpEntity::ControlSubTask`); every unit including it still builds
  identical.
- `src/Code/Animation/AnimBlendAssociation.h`: `ASSOC_FADEOUTWHENDONE` (0x8), a descriptive name like the others.
- No FAKEMATCHes, nothing in `config/nonmatching.csv`.

## Learned

- Original bugs reproduced: `CTaskSimpleFacial::Serialize` compares the task type with `TASK_SIMPLE_PAUSE`, so it
  always reports a serialize error; `CTaskSimpleFacial::GetAnimId` maps types 4 and 5 to curiosity and anger again;
  `CTaskSimpleDuck::ProcessPed` sets the shot-whizzing counter from `m_nLengthOfDuck` minus the elapsed time; the
  duck's `DeleteDuckAnimCB` marks the task finished when the move anim is gone *or* it isn't aborting.
- Writing the functions in the DWARF's line order gives the original's `.text` order without anything else: clang
  emits a function used before its definition right after its first user (`DropEntity` after `MakeAbortable`,
  `ChoosePutDownHeight`/`ReleaseEntity`/`StartAnim` after `ProcessPed`, the hold task's base destructor last), as
  `docs/decompiling.md` already says. Getting `DeleteDuckAnimCB` before `SetMoveAnim` needed the blend-in branch of
  `CTaskSimpleDuck::ProcessPed` first (`if (m_pDuckAnim == NULL) ... else if ...`), which is also the line order.
- Pairs of member stores often came out in the reverse of the source order (`FinishAnimShakeFistCB`,
  `ForceStopMove`, `SetDuckTimer`, the facial task's constructor); following the line table fixed every one.
- New symptom file `docs/symptoms/or-of-equalities-operand-order-threads-branch.md`; `shared-return-true-block.md`
  and `else-if-chain-tests-in-reverse.md` extended (`CanPedDuck`, `CTaskSimpleFacial::ProcessPed`).
- `CTaskComplexGoPickUpEntity::ControlSubTask` only got the stick magnitude's multiply order from the DWARF's locals:
  a `CVector2D vecStick` and `Magnitude()`, not two floats.
- `CTaskSimpleAffectSecondaryBehaviour::Clone` clones its task into a `pClone` local before `new` (a DWARF local);
  `CTaskSimpleDuckWhileShotsWhizzing::MakeAbortable` passes `iPriority` (not the constant) to the base call for the
  immediate case, or clang inlines the base function there.

## Next

- Chunk #180 is complete.
