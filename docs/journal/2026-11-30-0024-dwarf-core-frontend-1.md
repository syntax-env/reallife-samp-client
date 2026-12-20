# 2026-11-30: DWARF pass over World, user, Frontend_PC, FileLoader_overlay, MobileMenu and player

**Done.** I fixed locals, scopes, location lists and inlined calls against the original's DWARF in `World`, `user`,
`Frontend_PC`, `FileLoader_overlay`, `MobileMenu` and `player`. The bytes are unchanged on both architectures.

**Learned.**
- A local declared with no location, next to a second inlined call of the same helper, is a value computed and
  left unused. `FindObjectsKindaCollidingSectorList`'s `float Temp = pEntity11->GetBoundRadius();` is the
  original's: GVN merges its loads with the `if`'s copy and deletes the last one. That leaves two inline entries
  for `CEntity::GetBoundRadius`, at lines 2918 and 2919, and only the second one calls `CBoundingBox::GetBoundRadius`.
- A pointer that `dwcmp` shows with no location, while its twin cast holds the same register, was assigned later in
  the original. In `CallOffChaseForAreaSectorListPeds`, `pPed = (CPed *)pEntity;` sits inside the scan-code block
  (the lines show two blank lines there), and the scan code is read through `pEntity`.
- `=1 =0` against our `=0 =1` for a loop flag (`KeepUsingThisEntity`) was a reset moved out of both branches. The
  original resets the flag once, right after the `if (!KeepUsingThisEntity)` block. The line gap from 4554 to 4558
  shows where.
- When `posX = posY = posZ = 0.0f;` is a statement, the DWARF lists the variables in source order. When each one has
  its own initialiser on one line, they come out reversed. For constants, the listing order looks like the reverse
  of the order of their first values.
- `if (CSprite2d *pSprite = ...)` opens the lexical block the original has for a single `pSprite`.
- `CPlayerCrossHair::Render`'s shift loop counts `C = 3 .. 0` and writes `[C + 1]`. The location list (`=3 =2`)
  says so, and the bytes are the same as for the `C = 4 .. 1` form.

**Left.** `GetIsLineOfSightClear`'s two `GetSector` calls are attributed to the second loop of a tail-merged pair.
The array destructors are a name clash: `dwcmp` pairs `__cxx_global_array_dtor.4` with `font.cpp`'s. For
`CPlayerPedData::SetInitialState`, the original's `CVector2D::operator=` is at `Vector2D.h:79-81`, so the header
shape decides it. `MobileMenu::InitForPause`'s `bCanUseRadarTap` has no location in the original, and the `&&`,
negated `||` and ternary forms all change the bytes (a range check, `subs`/`cmp`/`blo`). `RedefineScreenUserInput`'s
`CursorMovement` and `CheckRedefineControlInput`'s `ControllerTypeJustUsed` are also left. So are
`DrawContollerScreenExtraText`'s `NumOptions` (`const=0` in the original), `DrawSlider`'s `sliderXY` (the original
inlines `operator-` on the next line, 1306), `LoadLevel`'s `startedLoadingIPLs` and `LoadCdDirectory`'s `isValid`.
