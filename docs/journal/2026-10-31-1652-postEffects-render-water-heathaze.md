# 2026-10-31: PostEffects Render's water block and heat-haze chain from the line table; the clamps reproduced

**Done**

- `CPostEffects::Render` (#73, `wip/Code/Renderer/PostEffects.cpp`): 3580 → 3608 bytes of 3656, idiff 0.786 →
  0.920; `MobileRender` 3208 → 3268 of 3292, 0.860 → 0.947. Still 35/45 (the seven tail-call functions wait for
  Render's and MobileRender's sizes).
  - The water block (2959-3026) rebuilt from the DWARF's locals (fDarknessMult 2965, fCurrentDepth 2969, a block
    `RwRGBA col` 2975, fXoffsetFactor 2976, r/g/b 2985-2987, plusR/G/B 2989-2991; fWaterGreenMax at function scope,
    2960) and the line table's statement order and columns: `r += plusR; if (r > 255) r = 255;`, the colour
    stores, then `gfWaterGreen += GetTimeStep(); if (gfWaterGreen > fWaterGreenMax) ...`, then fXoffsetFactor. The
    region now matches.
  - The heat-haze test reads `HeatHaze > 0 || g_fxMan.m_foundHeatHazeInfo || m_bHeatHazeFX || UnderWaterness >= ...`
    (lines 2917-2920 load them in that order) and its body is a four-way chain (2927, 2932, 2937, 2942: an `if (`
    each at two tabs, five lines apart). With the water block, the prologue's `vpush` now matches (no more d10).
  - `prefsMultiplier` is `1.0f` for the whole function in the DWARF, and line 2688's columns read
    `multiplier = m_colour1Multiplier * extraMultiplier` (both functions); the light-mult lines are compound
    assignments (columns, `docs/symptoms/columns-of-space-aligned-operators.md`).
  - The colour clamps now use the identity inline `peid()` the previous notes found, marked FAKEMATCH in the draft: it
    reproduces the original's clamp code exactly (the clamp region and the frame match), the real spelling is
    unknown.
  - SpeedFX's cutscene test moved out of `if (pVehicle)` (2819/2821 are at three tabs, inside the manual-speed `if`;
    the original loads `ms_running` for it on the null-vehicle path); same bytes.

**Learned**

- What's left in Render is exactly the six re-stores of lines 2711-2716 (24 bytes) and the SpeedFX tail sharing
  (~-22, see the draft's first comment). A self-assignment `col.red = col.red;` is removed by the first EarlyCSE
  (right after SROA, a writeback store) before GVN could hide it; `col` and `col2` stay in memory (the i32 loads for
  ColourFilter's by-value arguments). In the original both the clamp's col2.blue store and line 2716's are in the
  same final block, so at DSE time they weren't (or something read col2.blue between them): the gap is one blank
  line in MobileRender (3221), so it isn't code in the 14-line gap of Render.
- An `if (x > limit) x = limit;` shows as vmin/vmax at the condition's column
  (`docs/symptoms/if-clamp-becomes-vmin-at-the-condition-column.md`); the original's
  `SpeedFXManualSpeedForThisFrame` clamps at 0 in its own body (PostEffects.h:428), and Render's 2800 is such an
  if-clamp at 1.0; writing both that way changed no byte, so the draft keeps `CMaths::Max(CMaths::Min())`.

**Next**

- Render: find the spelling of lines 2711-2716 (the draft's first comment lists what was tried), then the SpeedFX
  vstr/vmov order (the fFwdSpeed path stores the manual speed before the call's argument copy in the original).
- MobileRender: the same re-stores; it's otherwise 24 bytes short.
- Radiosity: not worked on this session (the notes from the previous entry stand).
