# 2026-10-21: Code/FrontEnd WidgetRadar and the WidgetRegion units (#54, 13 of 17)

**Done**

- 13 units build from `src/`:
  - `WidgetRadar`, and `WidgetRegion` (the base class, with its nine-slice `DrawFrame`).
  - `WidgetRegion` `ArcadeStick`, `BasketBallJump`, `ColorPicker`, `Flick`, `Gang`, `Move`, `PoolBallInHand`,
    `PoolEnglish`, `Response`, `Sprint` and `Steer`.
- `WidgetRegionDriveHybrid` is in `wip/`, with 24 of 25 matching (`Update` is 8 bytes long). Its notes give the
  source shape the DWARF line table's columns pin down.
- New and extended headers:
  - New: `WidgetReplay.h` (partial: its layout) and `Vehicles/Floater.h` (`cBuoyancy`, `mod_Buoyancy`).
  - `CRect(CVector2D, float)` is inline (the original has no out-of-line copy).
  - `CVector2D`'s `operator/` and `/=` multiply by the reciprocal, as the original's inlines do.
  - `sprite2d.h` gains `DrawRectXLU` and `SetTexture(name, mask)`.
  - `TouchInterface.h` gains `IsTouched` and `IsDoubleTapped` for a widget ID.

**Learned**

- Several widgets scale by float literals in a double expression (`m_fElapsedTime * m_fFadeRate * 0.39f`): the pool
  holds the float widened to double.
- In `CWidgetRegionResponse::Update`, two stores to statics in one block come out in the opposite order to the
  literal pool's, so the source has them the other way round.
- `CWidgetRegion::DrawFrame` computes each rect field from the size expressions. Writing them from the previous
  rect's fields makes the compiler reload them after every call.

**Next**

- #54: `WidgetRegionLook`, `WidgetRegionRhythmSelect`, `WidgetRegionHydraulics`, and `DriveHybrid`'s `Update`.
