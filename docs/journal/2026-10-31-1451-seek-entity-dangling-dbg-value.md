# 2026-10-31: CTaskComplexSeekEntity's cbz: a dangling dbg.value from an inlined-away CreateSubTask(TASK_FINISHED)

**Done**

- `CTaskComplexSeekEntity<T>::CreateNextSubTask` (`src/Code/Task/TaskSeekEntity.h`) matches for every instance:
  the TIRED case ends with `pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);` (NULL, inlined away),
  and two empty labels (`case TASK_COMPLEX_TURN_TO_FACE_ENTITY: case TASK_COMPLEX_SEQUENCE: break;`, values
  unconfirmed) before TIRED put STAND_STILL ahead of TIRED in the case list. Every draft that emits a copy gains it
  (savegame_overlay 6, script9, TaskAttack, TaskGangs, PedGroup, script8/10, EventHandler, TaskGoTo, train; `make`
  stays identical).
- `ControlSubTask`: its final `m_pEntity` test is `cmp #0; beq` now too (the `m_pEntity == NULL` branch's NULL is
  `CreateSubTask(TASK_FINISHED, pPed)`); it's the same size as the original, only the AttachPedToEntity argument
  stores still differ (ours merges 0.2f and the weapon type into one `strd`).
- #99 (script11): looked at only; `casediff.py` shows ProcessCommands2000To2099's frame and most cases off (d8-d11
  against d8-d10) and 2100To2199 is a stub of 64 cases (6,676 bytes). Nothing changed.

**Learned**

- LLVM 5's `SelectionDAGBuilder` never puts arguments or values from other blocks in its node map (`getCopyFromRegs`
  doesn't), so every `dbg.value` of such a value dangles until the next `getValue` of it, possibly in a later block.
  A block that resolves a dangling `dbg.value` from an earlier block gives it that block's order, larger than all of
  its own, and `EmitSchedule` puts it before the first terminator: between a compare and its branch, which stops
  `cbz`. Its variable belongs to an inline with no code, so the DWARF never shows it
  (`docs/symptoms/cbz-blocked-by-a-dangling-dbg-value.md`). The order is reverse post-order: a switch's case blocks
  in reverse case-list order, so the case list matters (empty labels reorder it).
- Dangling NULLs (`dbg.value(null)`) are resolved by the next block that exports a NULL phi operand, right after its
  `movs rN, #0`; which variable's NULL range lands in which block is evidence for the block order and the
  assignments. The original's `pNextSubTask` NULL range in the TIRED block and the STAND_STILL inline's `pSubTask`
  NULL range in the LEAVE_CAR block both came out right only with the shape above.
- The previous sessions' claim that the original's inlined `iSubTaskType` has no location (the old TODO in the
  header) was wrong: both inlines have `DW_AT_const_value`, as ours.
- Tools: IR surgery (adding the `dbg.value` at the end of the previous block, or moving the STAND_STILL case last in
  the IR switch) reproduced the original first; a generator over the case orders then found the source shape.
  LLVM 5's sources (`ScheduleDAGSDNodes.cpp`'s `EmitSchedule`, `SelectionDAGBuilder.cpp`) explain the emission.

**Next**

- ControlSubTask's AttachPedToEntity arguments: the original materialises 0.2f first, stores the weapon type, then
  converts the heading (line 618's columns: 16, 51, 57); ours converts the heading early and pairs the 0.2f and weapon
  stores. Fixing it would give every instance's last template copy (savegame_overlay #152, script9 #106).
- `CCarCtrl::CreateConvoy`'s vehicle type test (cbz vs cmp/beq) may be the same mechanism: look for a NULL-returning
  inline or a call-less inline of a value the test reads in the block visited before it.
- #99 (script11) needs a full pass on ProcessCommands2000To2099's frame and a draft of 2100To2199.
