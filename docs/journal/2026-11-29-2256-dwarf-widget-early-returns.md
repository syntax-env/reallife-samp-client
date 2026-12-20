# 2026-11-29: DWARF of eight FrontEnd widget units: early returns, condition declarations, the original's names

**Done.** Brought the DWARF of `WidgetWager`, `WidgetThumbCircle`, `WidgetSaveNotification`, `WidgetRouletteSpin`,
`WidgetTapMeter`, `HoldEffect`, `WidgetInfoFrame` and `WidgetButtonAnimated` closer to the original's
(`dwcmp --types --scopes --loclists`), bytes unchanged on both architectures:

- **Early returns.** The four `Draw`s that wrapped their body in `if (m_Color.alpha) { ... }` return early instead
  (`if (m_Color.alpha == 0) return;`): the original declares their locals at function scope, and with the early
  return the epilogue rows of the return path (`WidgetWager.cpp:228` and the line-0 row after it) appear as in the
  original.
- **Condition declarations.** `CWidgetWager::Draw`'s five roulette widgets are `if (CWidget *pWidget = ...)`, each
  `pWidget` in a block of its own as in the original.
- **A local in its block.** `CWidgetTapMeter::RespondToTap` declares `bSuccess` inside `if (m_nState ==
  STATE_ANIMATING)` from the two level tests, and returns it from there (the original's block and line table).
- **The original's names and loops.** `CHoldEffect::UpdateAll`/`DrawAll` walk the chain with `pHoldEffect`, and
  `UpdateAll` keeps the next link in a block-scoped `pNext` before calling `Update`. The `AnyObjectEnabled`s use a
  function-scope `pObject` and a `while` loop (the original has no loop block).

**Left.** `CWidgetInfoFrame::Draw`'s `fGap` and `pText`: the original has both with no location, `fGap` on the line
of an inlined `CRect::Height`; what they held isn't in the DWARF, so they stay out.
