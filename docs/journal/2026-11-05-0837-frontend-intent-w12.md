# 2026-11-05: FrontEnd intent and naming, wave 12 (#1520, #302, #1523, #305, #1525, #306, #383, #1526)

**Done**

- Two PRs: (9/17) and (12/17), then (14/17) and (15/17). Widget flags, `MobileSettings` steering modes and touch
  layouts, font styles and orientations (hud.cpp's 25), languages (`Frontend_PC.cpp`'s menu cases),
  `HUD_COLOUR_LIGHTBLUE`, `DARK_SCREEN`, vital stats' skill stats (`FLYING_SKILL`...) by name; π constants as
  `HALFPI`/`TWOPI`/`PI / 4.0f` (same floats, same code on both builds); comments on the help text, the tap meter and
  thumb circle, the mission pack list.

**Learned**

- `CMenuManager::ProcessMissionPackNewGame` reads MPACK.DAT with a `uint8` counter against the file's size: a file
  over 255 bytes never ends the loop (marked `original bug`).
- `WidgetHelpText::RenderStat` and `CStats` treat stat 336 as the player's gang size, but `Stats.h`'s DWARF enum
  makes 336 `PASSED_SCRASH1` (the enum's other values fit their uses: 160, 223, 225, 229, 230). Left as a number;
  unconfirmed which is right (check the GXT's `STAT336` text).

**Next**

- (Corrected 2026-11-05: the menu screens and actions, hud.cpp's zone states and big-message rows do have DWARF
  names, in anonymous enums `tools/dwarf2h.py` drops; see `2026-11-05-1000-frontend-anonymous-enums.md`.)
  Still numbers, with no DWARF names: the menu screens and actions (`SwitchToNewScreen(n)`, `ProcessPCMenuOptions`'s
  cases), PcSave's error codes, hud.cpp's zone and vehicle name states and big-message rows, the float stats.
