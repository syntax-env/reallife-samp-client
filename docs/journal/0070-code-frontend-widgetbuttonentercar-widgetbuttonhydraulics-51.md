# 2026-10-20: Code/FrontEnd WidgetButtonEnterCar, WidgetButtonHydraulics (#51, 22 of 24)

**Done**

- `WidgetButtonEnterCar` (22/22) and `WidgetButtonHydraulics` (22/22) build from `src/`.
- `Rect.h`'s `operator==` now compares in the order `left, bottom, right, top`. The original's copies test the
  fields in memory order (`left, top, right, bottom`), and clang reorders them only from that source order.
- `Vector2D.h`'s `operator!=` is `!(v1 == v2)`, as the DWARF's inlining shows (`_Zne` inlines `_Zeq`).
- `TouchInterface.h` gains `LoadTextureDB`/`UnloadTextureDB`, `GetTouchPosition`, `GetTouchDelta` and `IsTouchDown`.
  `sprite2d.h` gains `DrawRotated`.
- Left in #51: `Widget` and `WidgetButtonAttack` (in `wip/`).

**Learned**

- In `CWidgetButtonEnterCar::SetEnterCarVehicleType`, each `case` has its own statement, even where two cases set
  the same texture. Duplicates are tail-merged after switch lowering, so the merged blocks carry no line of their own.
  Grouped `case` labels give the same table but a different block order. That includes `NONE` and `NOT_USED` before
  `CAR`, whose blocks merge with `default`. The gaps in the line table (unlabelled lines between labelled cases)
  revealed this.
- File-static variables (`static bool bAnchorSet, bMovementDetected`) are laid out in order of first use, not
  declaration. A wrong order only shows in the relink (a literal pointing at the wrong byte), not in `funcdiff`.
- `CRect`'s fields are `left, top, right, bottom` in memory, while its constructor takes `left, bottom, right, top`.
  A rect written field by field, with no inlined `CRect` constructor in the DWARF, is assigned member by member.

**Next**

- `Widget` (#51), then `WidgetButtonAttack` from `wip/`.
