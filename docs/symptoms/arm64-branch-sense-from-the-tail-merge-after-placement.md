# A branch's sense set by the tail merge after block placement

Family: 4.2

**Symptom:** arm64: one test reads `b.ls exit; b rest` where the original has `b.hi rest; b exit` (same blocks, same
layout, neither target next), both successors 50/50 at instruction selection, and the exit is a `return NULL` copy
(`mov x24, xzr`) that ten tests share.

**Why:** machine block placement first puts the test's own copy of the exit after it (`b.hi rest`, falling through),
then runs the branch folder: the tail merge keeps the copy that falls into the return block and turns the others into
branches, which go; in its next round `rest`, a join with two predecessors, has the test re-read as one of them and
FixTail writes `b.ls exit; b rest` because the exit isn't the next block any more. Which copy precedes the return
block (by frequency in the first layout) decides it; `-debug-only=block-placement,branchfolding` on an AArch64 debug
clang shows each step.

**Try:** the line table's columns for an `if` block the original had around the rest of the function: in
`p2define.cpp`'s `RxPipelineInsertDebugNode` everything after `lpipe = RxPipelineLock(pipeline)` sits one level deeper
from line 3163 on (the `for` at 3167:13, the `if`s' conditions at 3173:17 and 3184:17, against 9 and 13 in ours), so
the source is `if (lpipe != NULL) { ...; return pipeline; }` falling through to the function's last `return NULL`,
not an early `if (lpipe == NULL) return NULL;`. That changes which `return NULL` copy precedes the return block, and
the test keeps `b.hi`. (IR block order of the -O2 output, compiled with `-Xclang -disable-llvm-passes`, finds such
cases: moving any of 16 blocks to the end of the function gave the original's bytes there.)
