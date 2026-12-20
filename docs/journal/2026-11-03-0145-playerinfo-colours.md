# 2026-11-03: WidgetPlayerInfo.cpp's HUD colours named (#303, part)

Session: ai_2.

**Done**

- `WidgetPlayerInfo.cpp`'s seven `HudColour.GetRGB` indices use the `HUD_COLOUR_*` enum (the DWARF's, from #1417):
  white, green, red (twice), light blue, yellow. `make` stays identical.

**Next**

- #303: the chunk's other files and literals.
