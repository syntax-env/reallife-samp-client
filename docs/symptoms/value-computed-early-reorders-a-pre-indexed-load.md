# Two loads swapped next to a pre-indexed load: a later value is computed too late

Family: 4.3

**Symptom:** arm64 only, a neighbouring load comes before a pre-indexed one (`ldr x11, [x1, #0x20]; ldr x10, [x23, #0x18]!`) where the original has them the other way round, and only one inlined copy does: swapping them in the IR gives the bytes, so it looks like a pass moved them. `CMemoryHeap::MoveMemory`'s inlined `RemoveHeapFreeBlock` needed a hand-written body.

**Try:** computing the address the pre-indexed load writes back earlier in the source, when it's also used in another block (a `return`, a phi): `uint8 *pNewMem = (uint8 *)GetMemPtrFromHeapBlock(&pNewBlock->hb);` at its declaration, not after the call. The IR's load order doesn't change. The value's `CopyToReg` has no chain and keeps the early IR order, the pre-indexed load must wait for it in the bottom-up list scheduler, and so the other load is picked first (`-debug-only=pre-RA-sched`). The computation leaves no row, so the bytes only say "before the loads", not the line. The machine scheduler can't reorder these: AArch64's pre-indexed load has no memory operand and is a barrier.
