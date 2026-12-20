# `!x` or `x == NULL` on early returns: which failure blocks keep their own `return NULL`

Family: 4.2

**Symptom:** a function with several `return NULL`s inside a scope whose address-taken locals have lifetime markers.
Armv7 has the constant in each failure block, before the calls there (`movs r4, #0; bl RwStreamClose`), and those
blocks share their tail with the success path. Ours sets it after the calls in one shared block (the IR's `cleanup`,
with the `lifetime.end`s), so the failure blocks stop merging. Arm64 hides it: its constant comes after the calls
either way, so one source can look right there and wrong on armv7. Compiling with `-Xclang -disable-lifetime-markers`
matches the function, which shows the `cleanup` block is the difference, not the markers themselves.

**Try:** `if (x == NULL)` for `if (!x)`, when `tools/lines.py --cols` puts the load at the condition's first column (`!`
shifts it by one, and the branch keeps the `!`'s column). `!x` swaps the branch's successors, so mem2reg reaches the
success path first and `cleanup.dest`'s phi has the fall-through value in the middle. SimplifyCFG's
`FoldCondBranchOnPHI` threads the first constants of that phi, one at a time, and stops once the rest agree: with the
success value last, every failure block gets its own copy of the block, so the `return` phi's constants sit in them.
Eight markers are too many for JumpThreading (`Cost is too high: 8`), so only this path splits them. `RtPNGImageWrite`
(#1994): `png_ptr == NULL`, `info_ptr == NULL`, `rowPointers == NULL` and the DWARF's flat early returns gave both
builds, with no per-architecture macros. `-debug-only=jump-threading` and the phi's incoming order in
`-print-after-all` show it.
