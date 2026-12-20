# 2026-11-29: DWARF of font.cpp, glass.cpp, RealTimeShadow.cpp and CustomCarPlateMgr.cpp as the original's

**Done:** these four `src/Code/Renderer/` units now have the original's locals, scopes and location lists. Bytes are
unchanged: `make` and `make ARCH=arm64` are both identical. Functions that `dwcmp --types --scopes --loclists`
flags: font 17 to 9, glass 12 to 4, RealTimeShadow 11 to 1, CustomCarPlateMgr 11 to 4. Rows: font 41 to 41,
glass 14 to 12, RealTimeShadow 9 to 8, CustomCarPlateMgr 7 to 7.

**Learned:**
- More unused locals that are function-local statics: `CFont::PrintChar`'s `ShowLog` (an `int`, at function scope
  with no location, declared at 929 inside the style block). The same goes for
  `docs/journal/2026-11-29-2156-dwarf-renderer-specialfx-shadows-streaming.md`'s `Size`.
- `bGlassHit |= Test(...)` gives `const=1`, and `if (Test(...)) bGlassHit = true;` loses the in-loop `= false`'s
  constant too. The original's `=0 =1` is `bool bGlassHit = false;` at the declaration, kept with the reset before
  each object's loop (`CGlass::BreakGlassPhysically`).
- `RwV2d vx[2] = {{...}};` followed by `if (_vx) { vx[0] = _vx[0]; ... }` gives the original's constants-then-registers
  list (`CShadowCamera::ShadowRasterRender`). An `else` that assigns the constants doesn't.
- `ReadMetFile`'s `doIt` (`=0 =1` in the original) matches armv7 as `else if (A && B && C && D) doIt = true;`,
  but arm64 then misses by 4 bytes (`make ARCH=arm64` caught it, `tools/arm64link.py` named the unit): left as
  `doIt = C && D;`. Check arm64 even for changes that only move a constant into an `if`.
- Not every location-list hint is source: `bool first = false;` (`RenderFontBuffer`'s `first`, `const=0` in the
  original) and `float Width = 0.0f;` (`GetCharacterSize`) both change code. They were reverted.

**Left:**
- font: `ReadMetFile`'s `doIt` (above), `GetJIndex`'s dead `found` block (only on the abstract DIE), `FindSubFontCharacter`'s `Character`
  reassignments (the original assigns and falls through; ours returns from each case), `styleScale` (see the
  comment above `PrintChar`), and the order of locals declared on one line.
- glass: `CFallingGlassPane::Render`'s `Alpha` (`const=140` in the original), `CarWindscreenShatters`' `operator*`
  calls on other lines, and `HasGlassBeenShatteredAtCoors`' listing order.
- `CRealTimeShadowManager::Init`'s `type` (`r1 =+1`).
- CustomCarPlateMgr: `Initialise`'s five `const int32`s with no location (their initialisers are unknown),
  `GeneratePlateText`'s `plateText`, `index` and `letter`, and `LoadPlatecharsetDat`'s `tokenCount`.
