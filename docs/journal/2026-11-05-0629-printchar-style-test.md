# 2026-11-05: CFont::PrintChar without the invented height local (#865)

**Done**

- `font.cpp`, `CFont::PrintChar`: the FAKEMATCH `float h = RenderState.ScaleY * HeightBase * styleScale * 0.5f;` is
  gone. The style-2 block sets `styleScale` through a test of `RenderState.Style` (`if (RenderState.Style == 2)
  styleScale = 1.0f;`), and the height is written in the `CRect` again. All 62 functions of font.cpp match armv7, and
  `PrintChar` matches `lib/arm64-v8a` (funcdiff, 1376 bytes).
- `docs/symptoms/a-redundant-test-before-an-inlined-helper-stops-its-load-pre.md` extends §4.4's row on the or order.
- Checks: `make` is identical, the format check passes, font.cpp compiles for arm64.

**Learned**

- The DWARF's declaration lines gave it away: `output` 924, `styleScale` 926, `HeightBase` 933, `JIndex` 937, and the
  line table has no rows from 924 to 936. Something sat between `styleScale` and `HeightBase` that left no code: a
  computation of `styleScale` (the DWARF has it as the constant 1). A test of the style the block's condition already
  decides is what JumpThreading still sees (one load and one compare ahead of the inlined `GetJIndex`'s loads, past
  its 6-instruction scan); EarlyCSE removes it afterwards.
- `?:`, if/else, a switch and the if without an else all give the same bytes. The no-else form is used because it
  invents no constant; the other styles' scale isn't in the binary.

**Next**

- Other "one more instruction at JumpThreading time" FAKEMATCHes: look at the DWARF's declaration lines for gaps with
  no rows; a dead re-test of a known condition is a cheap candidate.
