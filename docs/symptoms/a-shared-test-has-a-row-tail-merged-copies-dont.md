# A shared test has a row, tail-merged copies don't

Family: 4.11

**Symptom:** the bytes match, but the original's line table has a row (at the start of a condition) on a block that
several switch cases or branches jump to, and ours has no row there at all; or ours puts the row at a `||`'s column
where the original has it at the condition's first character.

**Try:** write the block once and let the cases reach it (a `case` that falls through into the next, an `else` chain),
not one copy per case: BranchFolding tail-merges identical copies and drops their line, while a single source block
keeps it. `CTaskSimpleGangDriveBy::LookForTarget`'s three side styles each wrote `else if (nChooseSide == 1 ||
nChooseSide == 3)`; the original's row 8289:12 on the merged block only came back with the styles falling through to
one test, written as two ifs (`else if (nChooseSide == 1) ... else if (nChooseSide == 3)`), since a `||` puts the row
at the operator's column. The PC 1.0 build has the same form (#2436).
