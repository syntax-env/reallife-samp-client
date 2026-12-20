# 2026-11-30: #2815, the silent volume in Audio, the screen size and radar tiles in FrontEnd

## Done

- `AEBasicDefinitions.h`: `AE_VOLUME_SILENT_DB` (`-100.0f`), the dB value a sound or channel is set to when off
  and the floor volumes are compared with, in place of the literal in 19 Audio units (~100 uses; the
  `fRCCarDummyVolume` table keeps its number). `AEStaticChannel_PC.cpp` now includes `AEBasicDefinitions.h`.
- `Frontend.h`: `DEFAULT_SCREEN_WIDTH`/`DEFAULT_SCREEN_HEIGHT` (`640.0f`/`448.0f`), for the `/ 640.0f` and
  `/ 448.0f` scalings in the FrontEnd units that include it (Frontend, Radar, hud, MobileMenu, MobileMenuMap,
  MenuSystem, WidgetPlayerInfo). Renderer and the widget units that don't include `Frontend.h` keep the numbers.
- `Radar.h`: `RADAR_TILE_SIZE` (500) and `RADAR_MAP_HALF_SIZE` (3000) for the tile corner arithmetic in
  `Radar.cpp` (the float `3000.0f`/`500.0f` spellings stay numbers: a macro must expand to the literal as written).
- All names are ours (`// name ours, not the original's (unconfirmed)`).
