# 2026-10-21: Code/FrontEnd WidgetSlider (#55, 7 of 9)

**Done**

- `WidgetSlider` builds from `src/`, 27/27 on the first compile; `make` is identical.
- `WidgetRegionTouchLayoutSelection` is in `wip/` with 28 of 29 matching (its header is under `src/`).
  `OnInitialTouch` is 16 bytes long: clang turns the last 1/-1 choice into a select where the original keeps
  separate blocks. The notes in the file list the shapes tried.

**Learned**

- In a double expression, `x - y * 0.4f` becomes an add of `y * -0.4` with `x` first, while `x + y * 0.4f` puts the
  multiply first. The operand order tells the two apart (`CWidgetSlider::Update`).

**Next**

- #55: `WidgetRegionSteeringSelection`, then `TouchLayoutSelection`'s `OnInitialTouch`.
