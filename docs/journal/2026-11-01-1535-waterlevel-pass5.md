# 2026-11-01: WaterLevel pass 5 (#193)

**Done**
- `wip/Code/Vehicles/WaterLevel.cpp`: 53/58 to 55/58.
  - `RenderWater` matches: the out-of-world test is the in-world test `if (BlockX >= 0 && BlockY >= 0 && BlockX < 12
    && BlockY < 12)` around the edge tests (column 19 fits `BlockX >= 0 &&` as well as `BlockX > 11 ||`), with
    `bool bBlockOne = true;` and `bBlockOne = false;` at the top of that block, as `bBlockOne`'s location list says
    (1, then 0 on the in-world path, then 1 on an edge). The edge blocks only set what differs from the 0/1 defaults.
  - `WaterLevelInitialise` matches: the quad's first corner is `CRenPar(Z1, Big1, Small1, flowX1, flowY2)` (the
    original never loads `flowY1`'s slot: a slip in the game, kept). Both calls are `CWaterLevel::AddWaterLevel...(X1,
    Y1, ...)` with no casts, per their columns.
  - `TestLineAgainstWater`: `Int32 Index = -1;` (its location list starts at the constant -1) and the in-world part in
    an `else` block (`Value` at depth 4, column 20); no code change.
- Symptoms: `in-world-and-test-keeps-or-of-sign-tests.md`, `unused-scanned-value-means-a-swapped-argument.md`.

**Learned**
- Mapping a call's argument loads to locals through the DWARF stack offsets found a logic slip that looked like
  register allocation (the "flow conversions scheduled into other registers" of the last pass).
- `TestLineAgainstWater`'s 4 bytes: greedy lets BlockMaxY evict BlockMaxX from r1 and the first `m_aQuads` GOT value
  then keeps r1. Not the switch's empty cases, `default`, the `||` order, if/else vs `continue`, nor a single branch
  weight (IR surgery on every branch: three weights reach 976 bytes but none matches).
- `RenderHighDetailWaterTriangle_OneLayer`: none of the 720 orders of the six float delta statements (same order in
  both branches) changes its delta schedule.

**Next**
- `TestLineAgainstWater` (4 over) is all that keeps the unit out of `src/`; `_OneLayer` (same size) could go to
  `config/nonmatching.csv`. Unexplained columns there: 1569:20 (the whole block conversion on one column: a macro?),
  1581:46 and 1585:75 (the out-of-world tests' `&&`).
