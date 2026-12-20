# 2026-10-20: Code/FrontEnd WidgetList (#52, 3 of 4)

**Done**

- `WidgetList` (`CWidgetList`, the scrolling list widget) builds from `src/`. 32 of 33 functions match;
  `CWidgetList::OnInitialTouch` (same size) is taken from the original through `config/nonmatching.csv`.
- New hand-written `WidgetList.h`, with `ItemData`'s inline constructors and `Reset`.
- `Pad.h` gains inline bodies for `GetUpArrowJustDown`, `GetDownArrowJustDown`, `LeftShoulder1JustDown`,
  `RightShoulder1JustDown` and `GetAmountWheelMoved`. `Widget.h` gains `GetTouchAnchor` and `SetTouchAnchor` inline.

**Learned**

- `CRect::Init` assigns `left, bottom, right, top`, in the constructor's argument order. Our old order
  (`left, top, right, bottom`) let the SLP vectorizer merge the four stores into one `vst1`. The original keeps them
  scalar (`movw`/`movt` + `str`/`strd`) inside `ItemData`'s constructor. Every other unit still matches with the new
  order.
- The scroll deceleration is `m_fScrollVelocity - m_fRowHeight * 35.0f * m_fElapsedTime`. The `+ ... * -35.0f`
  form keeps the `vadd` operands the other way round.
- `CWidgetList` has no `GetName`, so it's abstract: `D0` is a `trap` and only `C2` is emitted.
- `OnInitialTouch` differs by one instruction pair. LICM hoists the x half of `Rect.IsInside`, and ours tests it
  with `cmp #1; beq` where the original has `cmp #0; bne`. Neither the loop exit (`break`, flag, index), the rect's
  construction (constructor, copy, members) nor the anchor's form changed it.

**Next**

- `WidgetHelpText` (#52).
