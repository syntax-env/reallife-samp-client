# 2026-10-31: TestLineBox_DW's y/z lines from the columns (chunk #81)

**Done:** `wip/Code/Collision/Collision.cpp` stays at 58/61, but `TestLineBox_DW` is down from two operand swaps to
one. The columns of every y/z line (the `*` at 13 and the `-`/`+` at 17, three tabs in) only fit
`y = rd.y * r + line.m_vecStart.y` and, for the `-` lines, `y = rd.y *-r + line.m_vecStart.y`. Multiplying by `-r`
keeps the source's operand order, and InstCombine turns the `fadd` of the negated product into the original's
`fsub`. That fixed the `-` z line (2228). The `+` z line (2236) still comes out `r * rd.z`: Reassociate orders the
operands by rank, and in our IR rd.z's loads rank after r.

**Tried without effect:** every declaration order of `recip, x, y, z, r` (the DWARF's listing order isn't the
declaration order), the `line.m_vecStart.c ± ...` forms, `-(rd.c * r)`. `CameraConeCastVsWorldCollision`: our draft's
locals, blocks (`pTemp` in its own block) and line order already agree with the DWARF; the gap is a register choice
(the original keeps pA in sl).

**Learned:** symptom `negated-multiplier-from-columns.md`.

**Next:** find what ranks rd.z below r in the original (`-mllvm -print-after-all` around Reassociate; the d[] array
may still be in memory when Reassociate runs); ProcessColModels as its own session.
