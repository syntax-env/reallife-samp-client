# 2026-10-20: Code/FrontEnd WidgetButton, WidgetButtonAnimated, WidgetButtonAnimatedArcade (#51, 20 of 24)

**Done**

- `WidgetButton` (the buttons' base class, 28/28), `WidgetButtonAnimated` (24/24) and `WidgetButtonAnimatedArcade`
  (17/17) build from `src/`.
- `sprite2d.h` gains `CSprite2d`'s constructor and both `Draw` overloads.
- Left in #51: `Widget`, `WidgetButtonEnterCar`, `WidgetButtonHydraulics` and `WidgetButtonAttack` (in `wip/`).

**Learned**

- A function the DWARF places in a header (`CWidgetButton::GetName`/`IsButton`, `WidgetButton.h:43-44`) can be weak
  in its own unit's object yet undefined in every other unit that uses it. Defining it `inline` in the unit's `.cpp`
  reproduces that.
- Named `CRect` locals (`RectUnfilled`, `Rectfilled` in the DWARF) keep their own stack slots. Temporaries share
  one, giving a smaller frame.
- `m_RectScreen = CRect(...)` (one inline constructor call) schedules differently from four member assignments.

**Next**

- `Widget`, `WidgetButtonEnterCar` and `WidgetButtonHydraulics` (#51).
