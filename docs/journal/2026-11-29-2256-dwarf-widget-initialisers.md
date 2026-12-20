# 2026-11-29: DWARF of seven FrontEnd widget units: initialisers, macros and condition declarations

**Done.** `WidgetList`, `WidgetButtonAutoHydraulics`, `WidgetButtonHydraulics`, `WidgetButtonBasketballShoot`,
`WidgetRegionRhythmSelect`, `WidgetRegionSteeringSelection` and `WidgetVitalStats`, bytes unchanged on both
architectures:

- **Initialisers at the declaration** where the original's location list starts with a constant:
  `CWidgetRegionRhythmSelect::Update`'s `nBeatType`/`nBeatNumber` (`-1`) and `bFoundBeatInfo` (`false`, with no
  `else`), `CWidgetVitalStats::Draw`'s `nItemsToDraw = 5`, `CWidgetButtonBasketballShoot::Update`'s `fMod = 1.0f`
  (then the stat), `fPeak = 0.4f` (then `+= fMod`, the line table's line 44) and `nRed`/`nGreen = 0`.
- **Calls the original doesn't inline.** `CWidgetList::Update` tests `this == m_pInitialTouchWidget[...]` and uses
  `ABS` on its local; `CWidgetButtonHydraulics::Update` calls `fabsf` on each `GetTouchDelta` (one call each, so not
  the `ABS` macro) and `atan2f` (the original's line 117 calls it directly, no `CMaths::ATan2`).
- **Condition declarations.** `if (CVehicle *pVeh = FindPlayerVehicle(-1, false))` in both hydraulics buttons
  (`pVeh` in its own block; `pVehicle` was our name).
- `CWidgetList::AlphabetizeSort`'s `pObject0`/`pObject1`, and `BuildRects` declares `fGap` before `fClientHeight`,
  which makes its `1.0f` a `DW_AT_const_value` as in the original.

**Left.** `CWidgetVitalStats::Draw`'s `nWeaponStatIndex` (no location in the original, a register in ours).
