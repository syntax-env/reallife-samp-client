# 2026-10-20: Code/Renderer windmodifiers and zonecull, worldscan in wip (#80, 2 of 4)

**Done**

- `Code/Renderer/windmodifiers.cpp` (2 functions, plus the inline `Update` in its header) builds from source.
- `Code/Renderer/zonecull.cpp` (25 functions) builds from source. Every function matched on the first compile.
- 123 units now build from source.
- `Code/Renderer/worldscan.cpp` waits in `wip/`:
  - `CalcNewDeltaVal` and `SetExtraRectangleToScan` match.
  - `ScanWorld` is complete but 28 bytes longer than the original. The register allocation diverges: the original
    keeps `Floor(lowestY)` and `Floor(highestY)` as floats across the left edge walk, while ours converts them
    first. Details are in the file's header comment.
- `weather.cpp` is the rest of #80.

**Learned**

- An inlined call's `DW_AT_call_line` gives the source line of every `Floor`/`Ceil`/helper call, even when its
  instructions were scheduled elsewhere. Dump them with `llvm-dwarfdump --name=MANGLED --show-children` and filter
  for the call lines. In `ScanWorld` they fixed the order of the statements around the delta computations.
- A loop bound written as `X < CMaths::Ceil(Max)` compares floats on every iteration. The original casts the bound
  to `Int32`, so the compare is an integer one and the inner loop gets vectorised (`SetExtraRectangleToScan`).
- `CalcNewDeltaVal`'s `isfinite` is libc++'s global template (`_Z8isfiniteIfE...`), not `std::isfinite`.

**Next**

- `Code/Renderer/weather.cpp` (#80), then back to `ScanWorld`.
