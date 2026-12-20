# 2026-11-05: FrontEnd's anonymous DWARF enums (#383, #1526, #306, #1525, #1524)

**Done**

- Named hud.cpp, Frontend.cpp and Frontend_PC.cpp's menu screens (`SCR_*`), menu entry actions (`MENUOPT_*`) and
  text kinds (`TI_*`), helper texts, mouse items, front-end sprites, redefine modes and errors, play modes, the
  classic controls (`CONT_*`), CHud's zone states (`ZONE_*`), the big-message rows (`BIG_MESSAGE_*`), the
  entry-exit states (`EE_*`) and `PcSave`'s error codes, all from the DWARF. Bytes unchanged on both builds.

**Learned**

- Wave 12 took these for numbers with no DWARF names: they're anonymous enums, which `tools/dwarf2h.py` dropped
  until #2115. Each one's `DW_AT_decl_file`/`decl_line` says which header owns it.
- The menu entry's byte at 9 (`m_Unknown9`, now `m_nTextType`) is its text kind: `TI_SLOT1`..`TI_SLOTCP1` are the
  save slots, `TI_MPACK` a mission pack, `TI_OPTION` an option the arrows change.
- The fading HUD items (`DrawFadeState`) share CHud's zone states: `ZONE_FORCE_ON` (5) is "shown, never fades".

**Next**

- `Menus.cpp`'s `aScreens[51]` can be `NUM_MENU_PAGES`, and its table's actions and targets names (#384/#1528).
- Other users of the new names: the big-message rows' callers (darkel.cpp, stuntjump.cpp, gamelogic.cpp, Crime.cpp,
  player.cpp, Camera.cpp), the entry-exit states in Control, MenuSystem.cpp's `DrawWindow` swirls.
