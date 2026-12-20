# A never-true test copied from a sibling block sets arm64's hoist order

Family: 4.2

**Symptom:** arm64 computes the two arms of a two-way `if`'s values in the wrong order (the else arm's arithmetic
first), armv7 matches either way, and the original's line table lists the arms in the order an `if (x == ...)` gives,
with an `else if` column (the condition at the `else if`'s offset) and a block of free lines before it. Inverting the
test fixes the bytes but contradicts the line table.

**Try:** compare the block with a sibling block of the same function: if a sibling is a three-way test whose lines,
shifted, fit the free lines exactly, the original copied it, and its first test can't be true here (it folds away
and leaves no code). `Interior_c::CalcExitPts`, exit point 4 (#1959): the loop starts at 1 and steps by 2, so the
copied `if (i == 0)` of exit point 0 is dead; with it, the `else if (i == m_numGotoPts)`/`else` arms come out in the
original's order on arm64, and the lines match exit point 0's plus 106.
