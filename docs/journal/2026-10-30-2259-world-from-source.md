# 2026-10-30: World.cpp builds from source (#136)

Third pass over `Code/Core/World.cpp` (88/90 in `wip/`); it now builds from `src/` with `make` identical.

## Done

- `ProcessVerticalLineSectorList_FillGlobeColPoints` matches: `int Sign = 1;` at its declaration and
  `if (LocalLine.m_vecEnd.z - LocalLine.m_vecStart.z < 0.0f) Sign = -1;` instead of `Sign = cond ? -1 : 1;`. The
  DWARF gives `Sign` a `DW_AT_const_value` of 1 (the `-1` assignment's debug value disappears when it's speculated),
  which is what pointed at it. The extra `CEntity**` phi and the loop test's compare order (the previous pass's notes)
  both went away with it; nothing in the loop changed.
- `ProcessLineOfSight` (same size; the two `YWithThisX` products' `vmul` operands commuted) went in
  `config/nonmatching.csv`, and the unit moved to `src/Code/Core/World.cpp`.

## Learned

- A const-valued local in the DWARF whose code still selects between two values is an initialised local flipped in
  an `if` (`docs/symptoms/const-local-initialised-then-flipped.md`). Check `locals.py`'s `= const` marks before
  fighting a phi.
- `ProcessLineOfSight`'s commuted `vmul` is most likely Reassociate's operand rank (`canonicalizeOperands` puts the
  lower-ranked operand first; `fdiv` and loads are "unmovable" and get their block's rank by position), so the
  original's `(tile - start.x)` term must rank at least as high as `DiCo`, e.g. through a `start.x` load that isn't
  CSE'd with the `if`'s (**unconfirmed**; check with `-mllvm -print-after=reassociate`). The loop copies, where the
  term uses the loop variable (a phi), already come out DiCo first.

## Next

- `ProcessLineOfSight` only, from `config/nonmatching.csv`.
