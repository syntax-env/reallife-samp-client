# 2026-11-30: #2815 final sweep: Ped, FrontEnd's screen size, font, NetMessages and the OS wrapper's keys

**Done** (leftovers the earlier #2815 agents reported, across directories):

- Ped.cpp: the look timers (`PLAYER_LOOK_AGAIN_DELAY` 2000, `PED_LOOK_AGAIN_DELAY` 4000), the buoyancy constants
  (`PED_BUOYANCY` 1.1f, `PED_DEAD_BUOYANCY` 1.8f), and the node searches' 999999.9f as pathfind.h's existing
  `PF_UNLIMITED_DIST`.
- MobileMenuMap.cpp and Frontend.cpp: the `640.0f`/`448.0f` that are the 640 x 448 layout screen (the map's limits,
  the touch scale, the wrap edge, the background box) as Frontend.h's `DEFAULT_SCREEN_WIDTH`/`_HEIGHT`.
- font.cpp: `FONT_FIRST_CHARACTER` (32), the offset between character codes and glyph indices.
- NetMessages.cpp: `PANEL_STATUS_MASK` (0xf) in `ApplyPanelDamageToCar`, with each mask commented with its
  `ePanels` panel. DamageMgr.h has no mask names to reuse.
- ANDKeyboard.cpp and LIBInput.cpp: the keyboard arrays and button container sized 100 are `OSKeyboardKey`'s
  `KK_MAX` (100), the enum they're indexed by.

All new names are ours (the DWARF has none for them; `cuenums` lists nothing "only in the original" there).

**Left as numbers on purpose:** font.cpp's 63 and 208 (glyphs drawn as glyph 0; what they stand for isn't clear
from the code) and its character mapping tables; Sprite.cpp's `640.0f / 448.0f` aspect (the cleanup agent moves
`DEFAULT_SCREEN_*` outside FrontEnd) and its one-off FOV and distance factors; 2dEffect.cpp (buffer sizes and data);
the OS wrapper's other buffer sizes, ms/ns conversions and UTF-8 bytes, and the four pointers and gamepads; Ped.cpp's
`1 /* ped nodes */` node types. Camera.cpp's `Process_*` functions weren't touched: open PR #2859 edits Camera.cpp.

**Checks:** `make` and `make ARCH=arm64` identical; `tools/cuenums.py --brief` over the changed objects gains no
"only in ours"; `tools/format.sh --check` clean.
