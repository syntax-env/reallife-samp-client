# 2026-11-04: the font styles and alignments from the DWARF (#389)

**Done**

- `font.h` gets the DWARF's two anonymous enums.
  - `font.h:141`: `CFont::SetFontStyle`'s styles, `FO_FONT_STYLE_BANK` 0 to `FO_FONT_STYLE_STANDARD_JAPAN` 6.
    `FO_FONT_STYLE_JAPAN` is a second name for 2, `FO_FONT_STYLE_SPACEAGE`.
  - `font.h:155`: `CFont::SetOrientation`'s alignments, `FO_CENTRE` 0, `FO_LEFT` 1, `FO_RIGHT` 2.
- Every literal `CFont::SetFontStyle(N)` and `CFont::SetOrientation(N)` is named: 142 calls in 38 files, sprite2d.cpp's
  among them. A literal style 2 is written `FO_FONT_STYLE_SPACEAGE`, the enum's first name for it.
- Left for the chunks that hold them (claimed when this was written): hud.cpp (#383) and the WidgetRegion units
  (#304: WidgetRegionSteeringSelection.cpp, WidgetRegionTouchLayoutSelection.cpp).
- Checks: `make` is identical, and the format check passes.

**Learned**

- My #389 note ("SetOrientation takes a plain unsigned char, no enum") was wrong. The parameter is a `uint8`, but the
  values are the DWARF's anonymous enum. A parameter's type doesn't tell whether its values have names. The list of
  DWARF enums with no enumerator in `src/` does (`docs/journal/2026-11-04-1600-weather-regions-birds.md`).
