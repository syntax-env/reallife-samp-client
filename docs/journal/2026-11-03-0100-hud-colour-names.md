# 2026-11-03: the HUD colour enum from the DWARF (#383, part)

Session: ai_2.

**Done**

- `hud_colour.h`: the DWARF's anonymous enum from the original's `FrontEnd/hud_colour.h:18`, `HUD_COLOUR_RED` (0) to
  `HUD_COLOUR_MAX_COLOURS` (16). `CHudColours::value` is sized with it.
- `hud_colour.cpp`'s constructor sets each colour by name. The table's RGB values fit the names: red 180,25,29;
  white; black; the entry/exit yellow 255,255,0.
- `hud.cpp`'s ten `HudColour.GetRGB`/`GetRGBA` indices are named. `make` stays identical.

**Learned**

- `CFont::SetOrientation`/`SetFontStyle` take `unsigned char` in the DWARF (`_ZN5CFont14SetOrientationEh`), so the
  font calls' literals have no enum to come from.
- Other units still pass colour indices as literals (`font.cpp` 9, `WidgetPlayerInfo.cpp` 7, `Frontend.cpp` 4,
  `Radar.cpp` 3, `loadingscreen.cpp` 3, and a few more): their naming issues can use the enum now.

**Next**

- #383: `hud.cpp`'s other literals (font styles, orientation and edges, which have no DWARF names).
