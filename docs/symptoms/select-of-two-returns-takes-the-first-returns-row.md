# A select of two returns takes the first return's row

Family: 4.11

**Symptom:** same bytes, but the original puts a function's last select (`movs r5, #7; cmp; movne r5, #-1`, with the
load of the flag it tests) on one row at a statement keyword's column one level deeper than the function body, some
lines before the closing brace, where ours has it at the `?:`'s condition (`return b ? -1 : 7;`, one row at the
condition's column on a statement at the body's level). This isn't only a `switch` or a loop header: with r15c,
`if (b) return -1; return 7;`, the same with an `else`, and `switch (b) { case true: return -1; default: return 7; }`
all give the select, the flag's load and the compare the row of the `return -1` (the `return` keyword's column, one
level in), so the line table can't tell them apart, only that it's no one-line `?:`.

**Try:** the two returns as statements of their own; pick between `if` and `switch` from other evidence.
`CPopulation::ChooseCivilianOccupation`'s end (Population.cpp:2522:3, closing brace at 2533) took the PC 1.0
build's `switch` (#2487); an `if (b) return -1; return 7;` gave Android the same bytes and row.
