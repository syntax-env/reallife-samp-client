# WidgetPlayerInfo font styles (#303)

**Done**: named WidgetPlayerInfo.cpp's three `SetFontStyle(CFont::UsingEFIGSLanguage ? a : b)` calls with the
DWARF's `FO_FONT_STYLE_*` (font.h:141): HEADING/HEADING_JAPAN (3/5), STANDARD/STANDARD_JAPAN (1/6) and
BANK/JAPAN_BANK (0/4). Also its weapon-slot test `m_nWeaponSlot < 2` as `WEAPONSLOT_TYPE_HANDGUN`.

**Learned**: each ternary pairs a Latin style with its Japanese version, which supports reading the values as font
styles. #1904 named only the plain-literal calls, so the ternary ones were left.

**Next**: `CHud::m_ItemToFlash` comparisons (3, 4, 10) have no DWARF enum; WidgetListText and WidgetRacing have
only counts, buffer sizes and cell indices.
