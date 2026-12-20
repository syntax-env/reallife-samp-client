# A negated value tested with `>` sinks its negation after the other sunk code

Family: 4.6

**Symptom:** arm64 only, at the original's size: in a branch that divides by a negated value (`fneg s6, s6; fdiv`),
two registers are swapped all through the branch (the value's and a loaded operand's, `s5`/`s6`), while the sibling
branches that divide by the value itself match. armv7 matches either way.

**Why:** with `if (f < -0.1f) { x = x / -f; }` the `fneg` is in the branch from the start, and InstCombine sinks the
code computed before the test and used only in the branch (here `fOffset = box - dot - 0.2f`) to the branch's start,
in front of it. With `f = -DotProduct(...); if (f > 0.1f) { x = x / f; }` the negation is computed before the test;
InstCombine folds the test into `f' < -0.1f` and only then sinks the negation, to the branch's start, so it ends up
before line 8558's sunk code (the dot product sinks later, in the InstCombine after inlining, and goes in front of
both). That instruction order changes the arm64 allocation. Found with the IR method: moving the `fneg` before the
sunk `fsub` in the optimised IR gave the original's bytes; `-print-after-all` showed the sinking in the first
InstCombine.

**Try:** negate the value where it's computed and test it with `>`, when the line table puts the test's operator at
the same column as the sibling branches' `>` and the DWARF's local order agrees. `CTaskSimpleGangDriveBy::FireGun`
(TaskAttack.cpp, lines 8559-8560 and 8587-8588): `fSideFrac = -DotProduct(vecShot, right); if (fSideFrac > 0.1f)
{ fOffset = fOffset / fSideFrac; ... }` matched both builds and removed `tools/dwcmp.py`'s local-order difference.
