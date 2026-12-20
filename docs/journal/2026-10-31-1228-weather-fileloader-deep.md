# 2026-10-31: weather (#80) and FileLoader_overlay (#137) deep dive

**Done:** `CWeather::RenderRainStreaks` matches (weather.cpp 15 of 17); `CWeather::AddRain` went from 1664 bytes
(idiff 0.80) to the original's 1660 (0.98). FileLoader_overlay.cpp: nothing new matches; the leads are below.

**Learned:**

- **AddRain: the last block works on `Pos`, not `RoughPos`.** The rows of the three `+=` statements in the
  `GetRandomNumber() % 3 == 0` block sit at column 11 with four tabs, which fits `Pos.x +=` and not `RoughPos.x +=`.
  With `Pos = RoughPos; Pos.x += ...; AddParticle(&Pos, ...)` (the `AddSandStormParticles` shape), `Pos`'s address
  escapes, so it stays in memory for the splash loop (the `SplashPos = Pos` memcpy) and `RoughPos` is promoted, as in
  the original (`docs/symptoms/vector-in-memory-because-a-later-call-takes-its-address.md`). The static `rainAlpha`
  is declared right before the `if (Rain > 0.1f || rainAlpha != 0.0f)` (DWARF line 1203), which only fixes the
  DWARF's order.
- **AddRain's last 10 instructions are one sunk conversion.** Moving `Splash_Num`'s `fptosi` back into the block
  before the outer loop's guard (IR surgery on named IR, compiled with `-disable-llvm-passes`) matches the whole
  function. InstCombine sinks it (the `Combine redundant instructions` after the first loop pipeline) because its
  only use, the hoisted `Splash_Num + 15`, sits in the loop preheader. The original's DWARF gives `Splash_Num` no
  location at all where ours has one (SP+36), so the source may not compute it the way the draft does. Not found:
  declaration order, `Rain + Rain`, non-const, five forms of the j loop's bound.
- **RenderRainStreaks:** `vec = CVector(0.1f * Wind * WindDir.x, ...)` per component (the original has no inlined
  `operator*` at lines 1610/1616) fixed the commuted multiply, and `rainAlpha[i] == 0 ||` first (the first `||` at
  column 25) fixed the literal pool (`docs/symptoms/or-condition-operand-order-sets-literal-pool-order.md`).
- **Update's locals differ from the DWARF's** throughout (`tools/dwcmp.py`: DesiredRain, MaxRainChange,
  MaxSandstormChange, pWeatherList and OldLightingFlash in their own blocks, the hStart..fFadeSpeed block); the
  draft's first comment lists them. Giving `pWeatherList` and `OldLightingFlash` alone their blocks changed the size
  (4876 bytes), so it needs the whole rebuild.
- **ReloadPaths/LoadObjectTypes (FileLoader_overlay.cpp), from the columns:** the keyword tests are
  `*pLine == 'p' && *(pLine+1) == 'a' && ...` (terms 17 columns wide), the source uses `if(` and `while((` without
  a space, the "end" test is nested in an `else { if (end) ... else { switch (status) { case LOADING_PATHS: ... } } }`
  (switch at column 5, case bodies at depth 5), and the empty-line test has all its instructions at one column (a
  macro?). None of that changed the code: the differences left are the `cmp; it ne; cmpne` the original if-converts
  for the empty test (ours `cbz`), the order of the two phi copies before the loop, and the "end" block's placement.
  Replacing the empty test's `switch` by an `or` branch in the IR changed nothing either, so it's later than the IR.
- **LoadCollisionFile:** after `new CColModel` / `SetColModel`, the original sets the outer `pColModel` to 0 (it
  knows it's NULL from `HasColModel()`), which needs a phi there; ours keeps the register. The SetLevel on NULL is
  the original's bug.
- **CObjectData::Initialise:** the DWARF has `bFound` as const 1 (never 0) and `loop++` as its own statement at
  line 3605 (column 11, six tabs), but the draft's `bFound = false` before the loop is needed for the size; a
  `for (;;)` with `loop++` at the end and `if (loop == nObjectIndex)` costs 32 bytes. Dropping the `info`
  reference (not in the DWARF) changed nothing.

**Next:** rebuild `CWeather::Update` from its DWARF locals and line table. AddRain: find a `Splash_Num` shape with
no DWARF location whose conversion stays before the loop.
