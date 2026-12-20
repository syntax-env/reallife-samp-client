# 2026-11-29: #1106: `StretchX`/`StretchY` read the screen size through a macro

**Done:** `StretchX` and `StretchY` in `Frontend.cpp` read `RsGlobal.screenWidth`/`screenHeight` through two
macros, `RS_SCREEN_WIDTH`/`RS_SCREEN_HEIGHT` (names unconfirmed). This fixes the three armv7 rows #2269 left in
`DrawBackground` (+0x86, +0x324, +0x34c). The dead block's FAKEMATCH stays, and #1106 stays open.

**Learned:**

- In the original, each inlined `StretchX`/`StretchY` test puts its load and compare at one location (1986:6,
  2005:6), the operand's start. With the member spelled out, the load takes the member's column and the compare
  `RsGlobal`'s. A macro puts all its tokens at the expansion point.
- MobileMenu.cpp's `SCREEN_WIDTH ((float)RsGlobal.screenWidth)` is not this macro: it misses (armv7 44/45, arm64
  40/45). No macro in `src/` has the plain expansion.
- Rows, counted as adjacent instruction pairs where one side changes location and the other doesn't (`lines.py --obj
  --cols`, the unit's 45 functions): armv7 104 -> 59, arm64 58 -> 46, no function worse; `dwcmp` unchanged.

**Next:** the dead block at lines 731-772 (#1106).
