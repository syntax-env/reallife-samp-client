# Calls kept apart by a NULL argument

Family: 4.4

**Symptom:** every `p = CreateSubTask(K, pPed); break;` of a switch is inlined in the original (one
`DW_TAG_inlined_subroutine` per call line, `DW_AT_const_value` K), but in ours adding the one call the original
has more (here `CreateSubTask(TASK_FINISHED, ...)`, where the draft had spelt its body out as
`m_pauseTimer = -1; p = NULL;`) makes none of them inline: SimplifyCFG sinks all the calls that end the join
block's predecessors into one call with a phi of K, and the inliner sees a variable type (`NOT Inlining:
cost=600` on `i32 inreg %.sink` in `-debug-only=inline`).

**Try:** pass `NULL` for the ped on the call whose callee doesn't use it. With two operands that differ, LLVM 5's
`SinkCommonCodeFromPredecessors` stops (it would need two phis), every call is inlined with its constant, and the
inlined copy's `pPed` is abstract-only, as in the original. `CTaskComplexDestroyCarMelee::CreateNextSubTask`
(TaskAttack.cpp, #1633): `p = CreateSubTask(CTaskTypes::TASK_FINISHED, NULL);` gave the original's 968 bytes and
DWARF (`CTaskComplexDestroyCar::CreateFirstSubTask` passes NULL the same way). See also the `return NULL;` row on
sinking calls in §4.4.
