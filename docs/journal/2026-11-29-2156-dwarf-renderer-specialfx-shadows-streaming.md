# 2026-11-29: DWARF of specialfx.cpp, Shadows.cpp and streaming.cpp as the original's

**Done:** `src/Code/Renderer/specialfx.cpp`, `Shadows.cpp` and `streaming.cpp` now declare their locals as the
original's DWARF does. Bytes are unchanged: `make` and `make ARCH=arm64` are both identical. Functions that
`dwcmp --types --scopes --loclists` flags: specialfx 21 to 2, Shadows 21 to 6, streaming 18 to 10. Rows whose start
offset only one side has: specialfx 52 to 48, Shadows 29 to 27, streaming 149 to 147.

**Learned:**
- A local the DWARF puts at function scope with no location, but with a declaration line inside a nested block
  (`CBrightLights::Render`'s `Size`, line 2032 in the last case), is a function-local static, as in
  `CFireManager::Update` (`static float Size = 0.1f;`; the DWARF types it `float`, not `const float`).
- `const=255` (printed as `18446744073709551615`) for a `UInt8` the code never assigns is an initialiser on an unused
  local (`UInt8 CurrentType = 255;` in `CBrightLights::Render` and `CShinyTexts::Render`): the switches read
  the member themselves.
- `x = A; if (c) x = B;` gives the location list `reg =B`, the register (the select) first and then `B`'s
  constant. The original's `d0 =2.25f` for `SHADOW_SCALE_FACTOR` in `StoreRealTimeShadow` is
  `= 1.5f; if (!GetIsTypePed()) = 2.25f;`. `=80 d8` for `radius` in `AddModelsToRequestList` is
  `float radius = 80.0f; if (currArea != AREA_MAIN_MAP) radius = 40.0f;`.
- A local whose only location starts at the function's entry, in an argument's register (`fZTimesA` in
  `CCheckpoints::SetHeading`, `D0`), is a copy of that argument (`float fZTimesA = fHeading;`). SelectionDAG places
  an argument's `dbg.value` at the entry block. **Unconfirmed**: what the copy was for.
- Columns tell `if(!x)` from `if (x)`: the `!` takes column tabs + 4 (`CastShadowEntityXYZ`'s early returns, 3456
  and 3464, at col 5 with one tab).

**Left:** `CCheckpoint::Render`'s `bRenderArrow` (`const=0` in the original, ours `=1 =0`, with the same `r8`
flag code), `CShadows::CastShadowEntityXY`'s same-line listing order and `bDoThisSegment`, `RenderStaticShadows`'
`useFullAlpha` (a `const bool` with no location: its initialiser is unknown), the three `Cast*ShadowSectorList`
`calls-moved` (clang-format splits the one-line condition of 2381), and streaming's register-level location lists
(`InstanceLoadedModels`, `AddLodsToRequestList`, `DeleteRwObjectsBehindCamera`, `RemoveLeastUsedModel`).
`LoadZoneVehicle`'s locals are at function scope in the DWARF, but its `if` is a positive test at one column
(6083:6, in every inlined copy in `LoadScene`), and declaring them after an early return costs rows: left as it was.
