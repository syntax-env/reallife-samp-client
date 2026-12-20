# A select of two constant assignments takes the then arm's row, or its closing brace's

Family: 4.11

**Symptom:** same bytes, but the original puts the instruction an `if (b) x = 3; else x = 4;` becomes (`rsbs.w r9, r0,
#0x4`, the select folded to `4 - b`) a few lines below the call that computes `b`, at a column one level deeper than
the `if`, where ours, a one-line `x = 4 - b;`, has it at the `-`'s column on the call's own line. With r15c the select
gets the then arm's row: its assignment's (line and the statement's first column) when the arm is a bare statement,
and the arm's closing `}` (line and the brace's column) when the arm is braced. So the distance from the test's line
says which: one line for a bare arm, three for `{`, the assignment and `}`.

**Try:** an `if`/`else` of the two assignments, with the arms braced or not as the distance says.
`InteriorGroup_c::SetupHousePeds` (#2696): GetRandomTrueFalse inlined at 1132 and the `4 -` at 1135:4, one level in
from the random-range test (1126:7), is `if (CGeneral::GetRandomTrueFalse()) { numPedsToCreate = 3; } else { ... }`
inside the test's braced `else`. See also `select-of-two-returns-takes-the-first-returns-row.md`.
