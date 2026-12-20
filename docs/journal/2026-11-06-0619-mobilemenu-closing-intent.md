# 2026-11-06 06:19: MobileMenu.cpp's closing intent pass (#1515)

## Done

`tools/dwcmp.py -a --types --inlined --scopes` on `MobileMenu.o` went from 122 lines of differences to one function
(`FlowScreen::Render`'s const locals, below), bytes unchanged on armv7 and arm64. `tools/cuenums.py` unchanged.

## Learned

- **`calls-missing fabs`/`sin`/`cos`** with nothing extra: the original called libc++'s float overloads
  (`fabs(float)`, `sin(float)`), which inline to `fabsf`/`sinf` and leave an inlined-subroutine DIE; ours spelled
  `fabsf`/`sinf` (builtins, no DIE). Same bytes.
- **`calls-extra CMaths::Min/Max` with nothing missing** is the `MIN`/`MAX` macro (as the docs say); every one in
  MobileMenu swapped without a byte changing.
- **`scope!` with the block's line equal to the local's declaration line** (`pSprite:1034` in a block `{1034 ...}`)
  is a declaration in an `if` condition: `if (CSprite2d *pSprite = CHID::GetHelpSprite(...))`.
- **A local whose block covers only a call** (`YesNoScreen::NoFunc`'s `callFunc`, in `{2088 +0x3e..+0x46}`): the
  original had `if (noFunc) { callFunc = noFunc; PopScreen(false); callFunc(NULL); } else PopScreen(false);`, the
  two `PopScreen`s hoisted into one (the line table branches on the test after `PopScreen`'s code).
- **SLP-vectorised pairs keep the first statement's line**: `DrawFeatheredQuad`'s `coords[i].x += ...;
  coords[i].y += ...;` show only the first line, which looked like one statement.
- **`calls-moved` to an earlier line** with no local there: a reassignment (`mouseLerp = Clamp(mouseLerp, ...)`)
  hoisted out of the branch that uses it; the line table's columns then gave an `if`/`else if` chain where we had a
  `switch`.
- `GetTitleSafeFontTop`'s `ySize` is the font scale (`float ySize = SCREEN_HEIGHT * 1.35f / 480.0f;
  CFont::SetScale(ySize);`), not the font height the last pass tried.

## Left

`FlowScreen::Render`'s five `const float`s (`circleInnerRadius`...) have no location in the original's DWARF and
come first in its listing; ours carry their values (a location list of constants). `static const` makes them
external variables instead; no spelling found that drops the location (unconfirmed what the original did).
