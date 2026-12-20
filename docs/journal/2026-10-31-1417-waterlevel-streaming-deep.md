# 2026-10-31: WaterLevel and streaming deep dive (#193, #65)

**Done**
- `wip/Code/Vehicles/WaterLevel.cpp` (#193): 38/57 to 45/57. Now matching:
  - `SetUpWaterFog`: `case1..case3` start at 0 (the DWARF's first location is a constant 0, then 1) and are set by
    three `if`s, `case3`'s first (line order); not computed as bool expressions.
  - `CreateBeachToy`: the `_ANY` towel and lounge choices are a `switch (beachToy)` (the line table has a `switch`
    at column 2 before the `ModelIndex` initialiser's row), and `if (!pComponent) return NULL;` with the body at depth
    1 (`CWorld::Add` is at column 2), so the three NULL returns share one block.
  - `FindNearestWaterAndItsFlow`: rewritten from its DWARF locals, which the tools didn't find
    (`docs/symptoms/no-dwarf-from-the-tools-but-the-definition-has-locals.md`).
  - `RenderFlatWaterTriangle_OneLayer` and `RenderFlatWaterRectangle_OneLayer`: `const int32 Try = 7;` (a constant
    local in the DWARF), `BaseTextureU -= Try;` and `if (Y3 - Y1 > 0) BaseTextureV -= Try; else ... += Try;`, the
    triangle's locals declared after the buffer flush, and the colour channels passed as `(UInt8)(...)` (no masks:
    `docs/symptoms/colour-macro-masks-the-original-lacks.md`). The triangle's vertex test was `>= 2046`; the original
    flushes at 2045 (a logic fix).
  - `RenderWaterTriangle`: guards with early returns and redundant `&&` operands
    (`docs/symptoms/redundant-and-operand-shows-as-the-and-column.md`); `RenderWaterRectangle` the same (now the
    original's size; only its tail call to `SetUpWaterFog` differs, which the assembler resolves).
  - `SplitWaterTriangleAlongYLine`: `Y2`/`X3` arguments and one `Interpolate(P1, P3, I)` the original passes
    (`docs/symptoms/equal-valued-arguments-decide-call-merging.md`).
  - `RenderHighDetailWaterTriangle`: early return and `X1 + 2 * (SizeInPolys / 2)` from the columns; still 4 bytes
    (register allocation).
- `wip/Code/Renderer/streaming.cpp` (#65): no new matches (98/127). `StreamOneNewCar` 360 to 364 of 372: the boats
  choice is nested in `if (m_bBoatsNeeded)` and followed by `if (MI < 0) { taxis }` (depths from the columns), with
  one `RequestModel` at the end. `RequestModelStream` lost a `status` local the DWARF doesn't have (still 4 bytes
  long).

**Learned**
- The colour macro's masks: the WaterLevel renderers convert each channel to a byte before the macro, like
  `CHeli::SearchLightCone`.
- A function the tools call "no DWARF" can still have all its locals in a DIE without a linkage name.

**Next**
- WaterLevel: the two `RenderHighDetail*_OneLayer` (case 0's colour conversion order), `RenderFlatWaterRectangle`
  (84 bytes: its tail-recursion loop), `WaterLevelInitialise`, `TestLineAgainstWater`, `RenderWaterFog`,
  `RenderBoatWakes`, `AddWaveToResult`, `RenderWater`, and `RenderWakeSegment` (not drafted).
- streaming: the size differences listed in the draft's first comment; `StreamOneNewCar`'s last taxi test is `cmp
  #1` in the original (`== true` didn't change it).
