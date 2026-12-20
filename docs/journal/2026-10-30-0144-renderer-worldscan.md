# 2026-10-30: worldscan from source, weather's AddSandStormParticles (#80)

## Done

- Promoted `worldscan.cpp` to `src/Code/Renderer/`: 3/3 functions match (`CWorldScan::ScanWorld` was 2440 bytes
  against 2412), and the linked library is byte-identical. `SetExtraRectangleToScan` joined the existing
  `src/Code/Renderer/worldscan.h`; the `wip/` copies are gone.
- `wip/Code/Renderer/weather.cpp`: `AddSandStormParticles` matches (14 of 17). `Update`, `AddRain` and
  `RenderRainStreaks` are left; the first comment says what's known about each.
- No FAKEMATCH: the worldscan changes follow the line table's columns and the DWARF's locals.

## Learned

- `ScanWorld`'s edge walks end in `while ((Floor(a.y) == Floor(b.y)) & (++count < NumHullPoints))` with `count`
  starting at 0: a bitwise `&`. The DWARF has `count` as `DW_AT_const_value 0`, and the original tests the count
  before the equality although both `floorf` calls come first; `&&` can't give that
  (`docs/symptoms/loop-test-count-first-with-bitwise-and.md`). This one change also moved the `Floor(lowestY)`
  conversions after the left walk, which was the "kept as floats across the walk" difference.
- The order the DWARF lists a function's locals in follows their first `DBG_VALUE` in the code. Matching ours to
  the original's listing found the `tempLeftValue`/`tempRightValue` initialisers at the declaration and the
  `leftValue = x; leftValue += difference * leftDelta;` split (`docs/symptoms/dwarf-local-order-shows-initialisations.md`).
- `MIN`/`MAX` against a running value take the new value first (`MIN((int32)Floor(v), tempLeftValue)`), and the
  `i == iHighestY` walks compare as ints (`tempLeftValue > (int32)CMaths::Floor(...)`)
  (`docs/symptoms/int-min-max-argument-order.md`).
- The last two swapped constant moves came from `Int32 C, C2, C3, NumHullPoints;`: `C` after `C2` matches
  (`docs/symptoms/preheader-constants-order-from-one-line-declaration.md`).
- `AddSandStormParticles`: `Pos = RoughPos; Pos.x += ...; Pos.y += ...; Pos.z += ...;` (the line table's column
  for line 1106 is the `+=`). Clang evaluates a compound assignment's right side first, which gives the
  `rand + RoughPos.z` operand order.
- Recompiling edited IR (`cc.sh --c f.ll`) reruns the IR optimizer and moves other things; with
  `-Xclang -disable-llvm-optzns` it only runs codegen, closer but still not identical to compiling the source.
  Source variants compiled in parallel were the faster way here.
- `RenderRainStreaks`' commuted x multiply is a Reassociate rank tie in the merged block (two phis' product against
  the WindDir.x load); y and z rank higher and get swapped. Putting the scalar in a float local or loading y/z
  before the `if` didn't change it.

## Next

- `weather.cpp`: `Update` (cold paths at the end, idiff 0.85) is the blocker for the unit; `AddRain` needs `Pos`
  kept in memory (its address escapes in the original somehow; it shares a stack slot with `RoughPos`);
  `RenderRainStreaks` could go in `config/nonmatching.csv` once the others match.
