# 2026-10-31: WaterLevel pass with the debug compiler (#193)

**Done**
- `wip/Code/Vehicles/WaterLevel.cpp`: 45/57 to 46/57. `AddWaveToResult(float, ...)` matches: the normal is
  computed in each branch (two inlined `CVector` constructors at line 1205, one at 1214, one `CrossProduct` after
  tail merging), with `CVector(2, 0, ...)`/`CVector(0, 2, ...)` in the `AlongX + AlongY < 1` branch and `-2` in the
  other (the draft used `-2` for both: a logic fix, the first triangle's normal had the wrong sign), and the sums
  written `(Val2 - Val1) * AlongX` (columns 29/37/54/62 at line 1204).
- `RenderWaterFog`: its first render state is `rwRENDERSTATEZTESTENABLE` (6), not `VERTEXALPHAENABLE`: a logic fix;
  the fader clamp is `if (fWaterFogInsideFader > 1.0f) fWaterFogInsideFader = 1.0f;` (line 5404, columns 7/28), and
  the flush test is `n == maxVertices` (the original compares `n + 1` with 2046). Still 12 bytes short.

**Next**
- `RenderWaterFog`'s flush test sits behind an extra `n < 0` test in the original; `TestLineAgainstWater` loads two
  global addresses twice; `WaterLevelInitialise`, `RenderWater`, `RenderBoatWakes`, the `_OneLayer` renderers,
  `RenderFlatWaterRectangle`; `RenderWakeSegment` isn't drafted.
