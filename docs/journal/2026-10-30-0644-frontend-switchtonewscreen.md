# 2026-10-30 06:44: Frontend.cpp SwitchToNewScreen and ProcessFileActions (#56)

## Done

- `wip/Code/FrontEnd/Frontend.cpp`: 44/45 functions match (was 41). `SwitchToNewScreen` matches, and with it
  `ProcessMenuOptions` and `ProcessUserInput` (they only differed in the branch to it). `ProcessFileActions` matches
  through a FAKEMATCH spelling (#702). Only `DrawStandardMenus` is left (8.1 KB against 9 KB, was 7.5 KB), so the
  unit stays in `wip/`.
- `DrawStandardMenus`: the subtitle switch (each case calls `TheText.Get` into `pMainString`; case 12 has its own
  block), the sliders' mouse handling (1621-1689) and the arrow position (1552-1564) now follow the original's code.

## Learned

- `SwitchToNewScreen`: SimplifyCFG folded `if (x != -2 && x != 0)` and the later `if (x == -2)`/`if (x == 0)` into
  one switch. The original's first `if` is `if (newCurrentScreen && newCurrentScreen != -2)` (the `&&` is at
  column 23 with tabs, right after the name), and the zero test later is `!newCurrentScreen`: the shared compare
  (after EarlyCSE) stops the fold. The zero test is an `else if` (the `-2` body skips it), though its column says the
  `if` starts its own line. Symptom: `docs/symptoms/value-tests-folded-into-one-switch.md`.
- Its inner `switch (CurrentScreen)` compares 35, 33, then 1 in the original: the case laid out right after the
  dispatch is compared last, so `case 1` comes first in the source.
- `DrawStandardMenus`'s DWARF has no subtitle string local, no save-slot `slot` local and no `bool8` flag: the
  subtitle goes into `pMainString`, the controller-screen flag is `OptionHighlighted` (bool, line 910; it gates the
  sliders' mouse handling through an `orrs`), the slot index is `tempOptionLoop` (line 1089, own block).
- The sliders' mouse handling: `if (CheckHover(0, ...)) MouseInBounds = N; else if (CheckHover(xbound +
  StretchX(3.0f), StretchX(RsGlobal.screenWidth), ...)) { MouseInBounds = N - 1; if (outside the slider)
  MouseInBounds = 16; } else MouseInBounds = 16;` (nesting from the columns: the inner `if` is one tab deeper).
- The arrow: `RsGlobal.screenWidth / 640.0f * pEntry->m_nX` (no 640 test, so not `StretchX`) minus/plus
  `StretchX(40.0f)`, minus half the string width for centred options.

## Next

- `DrawStandardMenus`: the arrow's `CRect` (1569), the helper-text tests (1579-1611), the save-slot block (1064-1186,
  with `tempOptionLoop` and `IsCloudSlot` where the DWARF declares them) and the loop preheader (the original hoists
  ~85 GOT loads; its frame is 0x250 against our 0x200), which only comes right once the body does.
- #702: find the original form of `ProcessFileActions`'s lines 2521-2534 (their columns don't fit the draft).
