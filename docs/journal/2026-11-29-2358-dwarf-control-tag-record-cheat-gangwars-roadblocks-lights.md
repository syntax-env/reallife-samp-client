# 2026-11-29: DWARF of tag, record, cheat, gangwars, roadblocks and trafficlights

**Done:** made the locals, scopes and location lists of six `Control/` units say what the original's DWARF says,
bytes unchanged on both architectures (`dwcmp --types --scopes --loclists`, flagged functions): tag 5 -> 0,
record 5 -> 1, cheat 6 -> 1, gangwars 6 -> 4, roadblocks 4 -> 1, trafficlights 3 -> 1.

**Learned:**

- `if (CWidget *pListText = CTouchInterface::GetWidget(...))` is what puts the widget in its own block that covers
  the rest of the function (the cheat menus): clang 5 emits a block for an `if`'s condition variable, though not
  for a `while`'s.
- `for (int32 i = n; i--;)` loops whose `i` the original has at function scope are `int32 i = n; while (i--)`,
  the form `entryexits.cpp` already uses.
- Wrapping code in a new block can make the rows worse even when the scopes come out right: the extra indent
  makes clang-format wrap lines that the original kept on one (with tab indents). `CreateDefendingGroup`'s
  `if (Magnitude2D() > 40.0f) { ... }` block was left out for that reason.
- `bool x = false;` at the declaration, instead of `false` set on each path that needs it, gives the original's
  `=0 =1` (`CreateRoadBlockBetween2Points`' `bStartFire`).

**Next:** what's left is listed in the pull request.
