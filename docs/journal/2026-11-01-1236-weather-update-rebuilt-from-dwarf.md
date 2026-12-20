# 2026-11-01: CWeather::Update rebuilt from the DWARF (#80)

**Done:** `wip/Code/Renderer/weather.cpp`'s `CWeather::Update` rebuilt from the original's locals, lexical blocks,
inlined calls and line table: 4860 bytes (idiff 0.85) to 4776 against 4784 (0.999), `tools/dwcmp.py` reports no
differences in locals or inlined calls. One block is left (the heat haze fade-in's clamp, 8 bytes, see the draft's
first comment and `docs/symptoms/else-if-arms-common-store-sunk-into-one-block.md`), so the unit stays in `wip/`
(15/17; `AddRain` unchanged). `CTimeCycle::GetWaterFogIntensityPercent()` got its inline body (TimeCycle.h:373 in
the original; nothing else uses it) and `IsRainy` tests `WEATHER_RAINY_COUNTRYSIDE` first (only weather.cpp uses it).

**Learned:**

- **The cold paths were block-placement ties.** All ten blocks the original moves to the end were rejected as
  `non-cold CFG conflict` exactly at the threshold; with the function's other blocks rebuilt, the integer
  frequencies rounded the original's way and all of them moved at once
  (`docs/symptoms/block-placement-tie-from-integer-frequencies.md`).
- **Logic and shape fixes from the DWARF:** no `NightFactor` local, the night ramp is written straight into
  `TrafficLightsBrightness` (the column of `= CClock::GetGameClockMinutes()` fits that name); the heat haze block
  declares `hStart`/`hEnd`/`hCurrent`/`mCurrent` from the members (not the inline getters), `bMinuteUpdate`,
  `bFadeIn` (`if (hCurrent >= hStart && hCurrent < hEnd)`), `bFadeOut` set with the inside-building fade speed, and
  the fade-out runs on `hCurrent >= hEnd || bFadeOut`; the water fog uses `GetWaterFogIntensityPercent()` with two
  separate `if`s and `!bMaximumWaterFogIntensityReached` first; `WindDir` starts as `WindClipped * 0.7f` per
  component and the wind code re-reads the time per block (`VarIndex = (GetTime() >> 10) % 16`), which fixed three
  commuted float ops through Reassociate's ranks; `WhenToPlayLightningSound` is
  `GetTime() + (20 - LightningDuration) * 150` and its test uses `CTimer::GetTimeInMilliseconds()` (with the direct member
  read MachineSink sinks the time load into the second test's block, which then isn't if-converted; that the
  original calls the getter there is **unconfirmed**: the DWARF lists no inlined copy at line 372, whose
  instructions all carry 372:6 or line 0); `Rainbow` uses the `ABS` macro;
  `HeatHazeFXControl *= HeatHaze` (columns 21/24).
- **Columns:** the game's `if (` puts the condition at tabs + 5 and a compare folded into its branch takes the
  branch's column (the condition's start), so a compare's column is the start of the `if`/`||` operand that holds it;
  this placed the fade-out test (`hCurrent >= hEnd`, 648:7) at the start of a depth-2 `if`.
- **Foggyness:** with `New == SANDSTORM || New == FOGGY_SF` SimplifyCFG makes a switch whose default edge lets the
  second jump threading copy the `Foggyness_SF` block; the other operand order matches
  (`docs/symptoms/switch-default-edge-lets-jump-threading-copy-the-next-block.md`).

**Next:** the fade-in/fade-out `HeatHazeFXControl = fHeatHaze` stores (find a shape whose join keeps a second
conditional or store-less predecessor through both SimplifyCFG runs); then `AddRain`'s `Splash_Num` conversion, and
the unit can move to `src/` with `AddRain` in `config/nonmatching.csv` if it stays.
