# A local in a block with no code changes mem2reg's order without DWARF

Family: 4.9

**Symptom:** `tools/m2rorder.py --search` says a loop's phi order needs one more alloca that isn't promoted on the quick
path, before some local, but the DWARF lists no extra local, and every initialiser or second store that does it leaves
a constant in some location list the original lacks.

**Try:** a local in a block that ends up with no code, such as a compiled-out validation loop (`{ RwUInt32 n; for (n =
0; n < pipeline->numNodes; n++) { } }`) before the locals: its two stores take it off the quick path, the empty loop
is deleted later, and LLVM emits no DWARF for a local whose lexical scope has no instructions. Look for line-table room
for it (lines with no rows before the first code). Any such local gives the same code and DWARF, so the binary can't
tell which the original had. `RxLockedPipeUnlock` (#1298: 65 code-less lines between its opening brace and the
parameter test).
