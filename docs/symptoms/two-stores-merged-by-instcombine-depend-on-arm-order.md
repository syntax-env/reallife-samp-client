# A row-less store of an if/else: InstCombine merged it, and the arm order decides

Family: 4.3

**Symptom:** an `if`/`else` that stores to one member in both arms: the original has one store with no row (line 0 on
arm64) and the address once before the branch, also with no row, in the function's opening or the compare's row. Ours
computes the address after the branch (armv7 12 bytes more), or keeps two stores with the return's loads after them
at the original's size. A local holding the address gives the code, with a local the DWARF lacks and rows of its own.
`RwIm3DSetTransformPipeline` (#484).

**Try:** make the arms start alike at -O0, and swap them. Clang evaluates a scalar `=`'s right-hand side first, so
`X = param` starts `load param, E, offset, address` and `X = Y` starts `E`. A read with no code at the head of the
other arm, `(void)(param != X)` (operands in that order), gives it the same start: the first SimplifyCFG hoists up to
the address, without a location, and EarlyCSE makes both stores use that one pointer. Then InstCombine's
`SimplifyStoreAtEndOfBlock` merges them with `getMergedLocation`, but it needs the same pointer and type: it visits a
branch's false successor first (`AddReachableInstrsToWorklist`), so the arm that loads `Y` must be the *then* arm, or
that load is already an `i32` (`combineLoadToOperationType`) and the types differ. So
`if (param == NULL) { read; X = Y; } else { X = param; }` matches and the swapped arms don't, from identical IR. The
read must keep a value (`(void)X;` emits no load; that EarlyCSE deletes the address first is **unconfirmed**, not traced) and come before the store. A
`DW_AT_location` range tells the source apart when the code doesn't: `pipeline = X = Y` also matched, but the original's
parameter location ends at the load that overwrites its register, so the parameter isn't assigned. `dwcmp.py
--loclists` compares shapes, so diff `llvm-dwarfdump -c`.
