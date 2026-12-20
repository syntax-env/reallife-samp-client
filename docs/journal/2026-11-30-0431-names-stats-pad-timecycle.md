# 2026-11-30: #2815, the constants in Stats, Pad and TimeCycle

**Done**

- `Stats.h`: `FIRST_INT_STAT` (120: `StatTypesInt[index - 120]`), the arrays' sizes, `MAX_STAT_VALUE` (a capped
  stat's 1000.0f) and `STAT_LIST_END` (the stats screen lists' -99); Stats.cpp: the new game's MAX_HEALTH and the
  cap on TimeLastEaten.
- `Pad.h`: `PAD_BUTTON_PRESSED` (255), `PAD_STICK_MAX` (128) and `PAD_TOUCH_STICK_DEADZONE` (64.0f), used through
  Pad.cpp's button and stick values (52 places).
- `TimeCycle.h`: the colour tables' `[8][23]` as `TC_NUM_TIME_SAMPLES` and `TC_NUM_WEATHER_TYPES`, the boxes' and
  the stored sun vectors' sizes; TimeCycle.cpp: those in the `% 8`/`/ 8` extra colour indices and the map's edges.

All names ours.

**Learned**

- Stats.cpp's and TimeCycle.cpp's entries only in the original (`RwTextureAddressMode`, `AssocGroupId`) have no
  expression in our source to put them on, like the script units' (header inline code we don't have).
- Pad.h's names are for every unit that reads the pad; only Pad.cpp uses them so far.
