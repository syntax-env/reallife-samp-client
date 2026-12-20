# 2026-10-20: Code/Renderer weather in wip (#80, 13 of 17)

**Done**

- `wip/Code/Renderer/weather.cpp` has everything but `RenderRainStreaks`. 13 of its 17 functions match,
  including the static initializer; the file's header lists what is left.
- Headers:
  - `weather.h` is complete, with the weather-type and region enums and the inline `IsSunny`/`IsExtraSunny`/
    `IsCloudy`/`IsRainy`/`IsSandStorm`. Their groups are confirmed by the bitmasks the switch lowering left
    (`0x4442a`, `0x22845`, `0x9090`).
  - `CClock`'s `GetGameClockHours`/`Minutes`/`Seconds` are inline, as the DWARF says.
  - `CAESound()`, `CAEAudioEntity()`/`~CAEAudioEntity()` and `CAEWeatherAudioEntity()` are inline.
    `CAEWeatherAudioEntity` has no destructor of its own, so the static's atexit registers
    `~CAEAudioEntity`.
  - `CCollision::DistToLine`, and `CPostEffects`' heat-haze settings.

**Learned**

- A `static const float` table used by one function shows up as local symbols inside `.text`
  (`_ZZN8CWeather6UpdateEvE13WindVariation`). LLVM's ARM constant-pool promotion moved it into the literal pool,
  and a plain `static const float` reproduces it.
- `name.body`/`name.init` symbols for a static local are GlobalOpt's work: a static pointer stored once with
  `new` became a global array plus an "allocated" flag (`RenderRainStreaks`' `xCoor`).
- Two stores in each arm of an if-chain: the order decides what is merged. Store A then B in two arms whose last
  stores match is shared as a tail at machine level. If a third arm ends with the same store, SimplifyCFG sinks
  that store into the join instead (`pPrevRain` and `StreamAfterRainTimer` in `AddRain`).
- An inlined helper with several returns can come out with its pointer selected rather than branched on
  (`Coors = TheCamera.GetPosition(); if (pCoors) Coors = *pCoors;` in `UpdateWeatherRegion`).

**Next**

- The next chunks. `weather` (layout, `Pos` in memory, `RenderRainStreaks`) and `VisibilityPlugins` (four
  functions) can be finished later.
