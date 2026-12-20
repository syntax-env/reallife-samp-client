# Code/FrontEnd/TouchInterface.cpp from source (#49)

## Done

- `LoadFromFile` and `GetWidgetValue2` match, so the unit moved from `wip/` to `src/Code/FrontEnd/TouchInterface.cpp`
  (57/58 functions); `Clear` (same size) went to `config/nonmatching.csv`. `make` is identical.
- Moving the unit needed two link-order fixes the draft never showed: `CreateListTextWidget` (both) and
  `CreateShopWidget` write out `DeleteWidget`'s body (the DWARF has no inlined `DeleteWidget` in them, and calling it
  placed `DeleteWidget` early in `.text`), and the static members are defined in the DWARF's order
  (`m_nMaxTouches` before `m_pszWidgetPositionNames` in `.data`).

## Learned

- `LoadFromFile` had three independent problems, found mostly from the line table's columns and the DWARF:
  - the unused locals `nWidgetPositions` (`DW_AT_const_value 0`) and `nWidgetPositionsArray[138]` were a counter and
    an array filled in the found branch: the counter's loop phi makes LoopSimplify split the line loop, which keeps
    the original's second LoadLine latch and its block layout
    (`docs/symptoms/dead-counter-splits-loop-duplicates-latch.md`);
  - the early return tests `bFullLoad` first (the `&&` column, 19, fits `bFullLoad==0`); tested second, jump
    threading copies OpenFile into both arms of the SetDir if/else
    (`docs/symptoms/and-operand-order-decides-jump-threading.md`);
  - the `> 480` edge adjustment keeps a store of the unchanged value: `x += -0.0f` does, `x -= 0.0f` doesn't
    (`docs/symptoms/subtract-zero-store-kept.md`). The original's spelling is unconfirmed.
  - The columns also say `pLine` is declared in the `while` condition (`while (char * pLine = ...)`, column 24, and
    it's at function scope in the DWARF) and that the PositionAndScale test is nested in `if (*pLine != 0)`; neither
    changes the code.
- In this file the original's `if` style looks like `if ( cond )` (condition columns one past `if (`), but not
  everywhere (`LoadFromFile`'s early return has none).
- A function called before its definition is placed where it was first called
  (`docs/symptoms/helper-called-before-definition-moves-it.md`).

## Not solved

- `Clear`: the first loop's delta. The original selects it in float registers (0.0f kept in s16, `vsubne` under
  `ittt ne`); ours goes through integers because `operator-`'s `CVector2D` comes back coerced to `i64`. Every
  if/else, ternary and `invalidDelta` form tried compiles the same (1740 bytes, or the draft's 1712). The line
  table puts all the tests on one line (1108), starting `if ( ( m_vecCachedPos[ndx].x == 0.0f &&
  m_vecCachedPos[ndx].y == 0.0f ) || ...` (columns 30, 40, 63, 75) with the button test last (column 8); the rest of
  that line isn't worked out.

## Next

- `Clear` from `config/nonmatching.csv`, starting from line 1108's columns.
