# 2026-10-21: Code/FrontEnd WidgetRegion Look, Hydraulics and RhythmSelect (#54, 16 of 17)

**Done**

- `WidgetRegionLook`, `WidgetRegionHydraulics` and `WidgetRegionRhythmSelect` build from `src/`; `make` is identical.
  Only `WidgetRegionDriveHybrid` (in `wip/`, 24 of 25) is left in #54.
- New header `OSWrapper/OS_BASE/LIB/LIBInput.h` (`LIB_PointerGetButton`, `LIB_PointerGetCoordinates`); that the
  original declared them in such a header is **unconfirmed**.

**Learned**

- `CWidgetRegionHydraulics` combines its float compares with a bitwise `&`, which gives the original's predicated
  `itt eq` chains; its model switch only matched with the cases in the order of the original's blocks.
- `CWidgetRegionLook` squares with `powf(x, 2.0f)`; clang keeps the call.
- `CWidgetRegionRhythmSelect::Update`'s `nPrevDir` switch needs an explicit `default: break;`: without it, the
  cases' shared tail rematerializes 255 instead of reusing the register.

**Next**

- #54: `DriveHybrid`'s `Update`. Then #55.
