# A jump table whose row is at an if's condition column

Family: 4.11

**Symptom:** the original's jump table (`tbb`/`tbh` on a model index or other value) matches a `switch` of ours byte
for byte, but its compare's row is at a column a `switch (` can't give at that depth (`CAutomobile::PreRender`: 7790:5
at one tab, where `\tswitch (` would give 2), and a case's extra test (`if (m_aCarNodes[CAR_MISC_A])`) has its rows on
a line far to the right of where it would be on a line of its own (7880:51), sharing the line with a compare at :10.

**Try:** an if/else chain on the same value, each arm one `if (x == N)` / `else if (x == N && extra)` (with `x == A ||
x == B` for shared cases): SimplifyCFG folds the compares into the same switch and jump table, so the bytes don't change,
but the rows take each condition's start column and an `&&`'s second test lands on the `else if` line. `CAutomobile::
PreRender`'s component chain (#2655), identical on armv7 and arm64 either way.
