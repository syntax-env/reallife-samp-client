# 2026-11-01: WaterLevel pass 4 (#193)

**Done**
- `wip/Code/Vehicles/WaterLevel.cpp`: 49/58 to 53/58. Three logic fixes the original's code shows:
  - `RenderFlatWaterRectangle` matches: the Y split's second (tail) call passes `P2` as the third corner, not `P3`
    (the original's tail-recursion loop carries the old `P2` there; a slip in the game, kept).
  - `RenderHighDetailWaterTriangle_OneLayer` (1828 to 1884 of 1884 bytes): it branches on `X1 == X3` and starts from
    corner 1 (deltas towards P2 and P3) or corner 2 (`StartCoorsX = X2`, `StartCoorsY = Y2`, deltas `X1 - X2`,
    `Y3 - Y2`, `P1 - P2`, `P3 - P2`); the base texture coordinates come from `StartCoorsX`/`StartCoorsY`, not
    `X1`/`Y1`; `TempColourBufferIndex = 0` comes before `RenderAndEmptyRenderBuffer()` (line 2792 before the call on
    2819); the index `[+2]`/`[+5]` is `V - (SizeInPolys - YLoop + 3)`.
  - `RenderHighDetailWaterRectangle_OneLayer` matches with the same `TempColourBufferIndex` order (line 3405 before
    the call on 3437); `RenderHighDetailWaterTriangle` and `RenderWaterRectangle` follow.
  - `RenderWater` (2812 to 2848 of 2864): the block ranges initialised at their declarations (their location lists
    hold 0.0/1.0 from the top of the loop body), and the highlight shifts take both random numbers before the `+=`
    lines.
  - `CRenPar::Interpolate` is written `Par1.m_Z*(1.0f-I) + Par2.m_Z*I` per its columns (no code change).
- Symptoms: `tail-recursion-loop-shows-which-arguments-the-calls-pass.md`,
  `parenthesised-subtraction-keeps-its-addend.md`, `global-reloaded-after-a-call-between-its-assignments.md`,
  `parameter-kept-in-a-register-means-a-use-of-the-merged-local.md`.

**Learned**
- Reading what a back edge of a tail-recursion loop carries is a quick way to check a recursive call's arguments.
- `RenderWater`'s out-of-world test: the original's `X > 11 || Y > 11` then `(X | Y) < 0` comes from an or-tree in
  which the two `< 0` tests are or'ed directly; with any order of four plain terms the first SimplifyCFG builds a
  left-nested chain and InstCombine reassociates each coordinate's pair into a range check. Rereading the array in the
  `X < 0` term (`m_BlocksToBeRenderedOutsideWorldX[Block] < 0`) or writing `(BlockX | BlockY) < 0` reproduces it (8
  bytes from the size); neither has evidence, so the draft keeps the plain test.
- `RenderWater`'s `else if (BlockY == 11)` is speculated into selects in the original (`it eq; addeq` on a two-float
  table, `moveq r9, #1`) and compared as a 32-bit value, where X's tests use `uxth`; trimming the edge blocks'
  redundant assignments changes nothing.
- In `WaterLevelInitialise` the line table puts the character test at depth 2 (Flags is declared beside the floats,
  column 9) and the quad call passes `X1, Y1, ...` with no casts (`CWaterLevel::AddWaterLevelQuad(` at column 4,
  `X1` at 35); a `continue` shape changes nothing.

**Next**
- `RenderWater` (16 short: the two points above), `WaterLevelInitialise` (16 over: register allocation of `pLine`),
  `TestLineAgainstWater` (4 over), `RenderHighDetailWaterTriangle_OneLayer` (same size: the delta subtractions'
  schedule after the loop guard; statement order inside the branches changes nothing). In `TestLineAgainstWater` the
  block test's `&&` is at column 75 of line 1585, which the draft's text doesn't reach (a longer expression:
  unconfirmed).
