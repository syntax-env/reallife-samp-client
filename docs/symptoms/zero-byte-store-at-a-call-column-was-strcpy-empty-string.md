# A zero-byte store at a call's column was `strcpy(buf, "")`

Family: 4.11

**Symptom:** same bytes, a `strb rN, [...]` of 0 clearing a `char` array's first byte, but the original's row puts the
store a few columns before the array's own column (the address `add`, where the array isn't at offset 0), 7 columns
apart, where ours (`buf[0] = 0;`) has the store at the `=` and the array 14 or more columns before it.

**Try:** `strcpy(buf, "");`. LLVM's library-call simplifier turns `strcpy(x, "")` into a one-byte `memcpy` and then a
store of 0, so the code is the same; the store keeps the call's location (`strcpy`'s column) and the array's address
its own, `strcpy(` (7 columns) further on. `CAnimNameDescriptor::Clear` (Task/TaskAnims.h, #2709): the original's
TaskAnims.h:55:6 and 56:6/56:13 (`m_animGroupName` at `this + 0x18`), reproduced in `ProcessCommands1800To1899` and
`_GLOBAL__sub_I_TaskGoTo.cpp`. **Unconfirmed** against `memset(buf, 0, 1)`, which is also 7 columns to the
buffer and also becomes the one-byte store.
