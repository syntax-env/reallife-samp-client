# 2026-11-02: FAKEMATCH cleanup, batch C (scripts, carctrl, pathfind)

## Done

Eight FAKEMATCH markers gone (`make` identical throughout):

- **#970** `script10.cpp` case 1958: the `-4000` default goes through `tempfloat` (one float, three stores) instead of
  TempCoors's three fields; the z-first store order is gone. Same bytes, and `tempfloat` has no location in either.
- **#1014** (part) `script12.cpp` case 2499: the bool hit flag isn't contradicted: `bool bFound = false; ... = true;`
  gives the same `DW_AT_const_value (1)` the original has. The integer parameter copies keep their FAKEMATCH.
- **#808** (part) `carctrl.cpp`:
  - `UpdateCarOnRails`: `((double)CTimer::GetTimeInMilliseconds()) >= (TimeToLeaveLink + TimeToGetToNextLink)`
    instead of the `(Int64)` cast; all four columns fit.
  - `FindGhostRoadHeight`: heights first, then distances (OldH, NewH, OldD, NewD), from the inlined `GetCoors`
    records' lines and which node each range computes.
  - `ClipTargetOrientationToLink`: the draft had RoadWidthLeft and RoadWidthRight swapped throughout (columns); with
    them swapped back the declaration order is the natural one, each width is set on its own line, and the final
    adds are `MAX(...) + OldTargetOrientation` / `MIN(...) + ...` (the macro's column).
  - `WeaveForOtherCar`: the Start, Start, Delta, Delta declaration order is the original's (stack slots follow it, and
    the DWARF's listing comes out the same): comment kept, marker removed.
  - `SteerAICarWithPhysicsTryingToBlockTarget_Stop`: the law test before `DistSqr` is the original's order; the
    column the issue read as contradicting it is the `&&` the merged test takes.
  - `IsThisAnAppropriateNode`: the two parking cases' own `FindObjectsKindaColliding` tests are tail-merged and leave
    one inlined `GetCoors`, as in the original (`dwcmp --inlined` clean).

Not solved (notes on the issues): #1006, #1014's integer copies, #808's `SetCoordsOfScriptCar`
(`__builtin_expect`) and `PickNextNodeTo*` (`(void)` and `(Int8)`), #819, #1015, #1075, #1184.

## Learned

- Columns settle a lot: an operand's column is its expression's start (a call's qualifier, a paren), a binary
  operator's is the operator, and the names' lengths shift every later column. Comparing our columns with the
  original's, offset by the statement's start, picked the `(double)` spelling and showed the swapped names
  (`docs/symptoms/columns-show-swapped-variable-names.md`, `double-compare-becomes-64-bit-integer-compare.md`).
- A merged `&&` test carries the `&&`'s column even when it is the last operand
  (`merged-and-tests-take-the-and-column.md`); a continuation line's tab count is free.
- `DW_AT_const_value (1)` on a bool set false then true is normal (`bool-false-then-true-gives-const-value-one.md`).
- A quick harness (compile one variant with `GTASA_CLANG=linux`, `funcdiff -f`, `lines.py --cols --obj`) tests 8-24
  variants in seconds; worth it for statement-order questions (all 24 orders of `FindGhostRoadHeight`).

## Next

- #1006: `while ((i--) && !LatestCmpFlagResult)` puts the decrement at the paren and the `&&` six columns right, as
  in the original, but one column early; something one character long sits before `(i--)`.
- #1014's integer copies: probably the module-level InstCombine's "load only stored → integer load", which needs the
  floats not promoted by the early SROA (an address use that goes away later); not tested.
