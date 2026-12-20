# An inlined parameter with no location was passed as an expression

Family: 4.11

**Symptom:** bytes match, but `dwcmp --inlined` lists an inlined callee's parameter as `original -` (no location at
all, `[abstract only]` in `tools/locals.py`) where ours has a register. The callee uses the parameter only negated or
otherwise transformed (`-delta >= 256`, `-delta - 32`), and reassigning it inside the callee (`delta = -delta;`)
leaves ours with the register too.

**Try:** the transformation at the call site: the caller passes the expression (`HeapReallocSmaller(heap, block,
newSize, blockHdr, -delta)`) and the callee uses the parameter as it comes. The inlined parameter is then bound to a
value no register holds (`-r6`, folded into a `cmn` and a `subs`), which clang 5 can't describe, so it gets no
location, as in the original. `RxHeapRealloc`'s inlined `HeapReallocSmaller` (p2heap.cpp, #2415; both builds
identical either way, armv7 and arm64 DWARF only right this way).
