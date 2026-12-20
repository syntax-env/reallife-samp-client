# A `reg + N` range at a block's end is a dead `p + 1` InstCombine salvaged

Family: 4.11

**Symptom:** the original's location list for a pointer local has a `DW_OP_reg12 W12, DW_OP_plus_uconst 0x4` range
on the last instruction of the entry block (then `w12` again), ours has none. In `baresamp.cpp`'s
`ImageResampleGetSpan` (arm64) the pointer is `rpSpan`, the `+ 4` its `rpSpan++` in the `else` part.

**Why:** LLVM 5 writes `DW_OP_plus_uconst` on a register only through `salvageDebugInfo`, when InstCombine erases a
dead GEP with a dbg.value; CodeGenPrepare's `placeDbgValues` then moves that dbg.value after its new operand's
definition (another block). So the original's `p + 1` died and ours lives. Ours is kept by InstCombine's GEP-of-GEP
merge, which "waits until the source is folded" while `p`'s own value is a two-operand GEP (`(T *)base + i`): the
`p + 1`'s field GEPs never merge, so it keeps its uses. An IR edit making that GEP a three-operand one reproduces the
original's location list exactly (`tools/dwcmp.py --loclists`); which source did it is still open there.

**Try:** compare the location lists first (`tools/dwcmp.py --loclists`); a salvaged `+ N` tells which pointer
increment the original's InstCombine folded away, and its GEP chains are worth checking in the IR after the first
`Combine redundant instructions` (`-mllvm -print-after-all -mllvm -filter-print-funcs=MANGLED`).
