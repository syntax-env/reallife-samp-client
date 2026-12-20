# 2026-11-04: arm64 wave 7, Renderer, RwStuff and Objects (#1874, #1795, #1870; #1793, #1794, #1797, #1799, #1801, #1802 looked at)

#1789, #1790, #1798, #1803 (Pipes, glass, Lines, RealTimeShadow) and #1838, #1839 (Effects) were claimed by the
maintainer, so I left them.

**Done** (armv7 `make` identical, `make ARCH=arm64` identical)
- `lights.cpp` and `MemoryMgr.cpp` link from source on arm64 (rows dropped from `config/nonmatching-arm64.csv`).
  Functions matching on arm64 (`funcdiff.py`): lights 24 -> 25/25, MemoryMgr 30 -> 31/31, Coronas 14 -> 15/16, Object
  54 -> 55/57. armv7 unchanged (all still match).
- `SetLightsWithTimeOfDayColour` (lights.cpp):
  - the directional colour is `CMaths::MultNorm(CTimeCycle::GetDirectionalRed(), CCoronas::LightsMult) * 1.5f`: the
    `LightsMult` load is at column 98 and the `*` at 120 (124:98, 124:120), which only fits the timecycle value first.
    That fixed the scheduling of the whole directional block.
  - the lightning flash sets each colour with a chained assignment over three lines (`a.red = a.green = a.blue =
    1.0f;`): arm64 stores blue and green merged (`stur x8, [x21, #4]`) and red alone. An IR permutation search over the
    six stores only matched with green before red; the columns (108:36, 109:38, 110:37) are the three `=`s
    (`docs/symptoms/arm64-three-line-chained-assignment-merges-the-inner-stores.md`).
- `mallocAlignPC` (MemoryMgr.cpp): the mask is `~((uintptr_t)align - 1)`: arm64 sign-extends `align` once and negates
  it in 64 bits (878:53 the conversion, 878:62 the `~`).
- `CEntity::ProcessLightsForEntity` (Coronas.cpp): the 2d-effect loop's counter is widened to 64 bits but its exit
  compare stays 32-bit in the original. IndVarSimplify does that when the counter's first 64-bit extension is a `zext`;
  `(u_native)this + (UInt32)C` in the corona IDs gives exactly the original on both builds (the spelling is
  unconfirmed; `docs/symptoms/arm64-narrow-loop-compare-shows-a-zero-extended-counter.md`).
- `CObject::Init`: `m_remapTxdName = NULL;` is line 451 (armv7's line table, column 17) and `m_pRemapTexture` 456, so
  `m_remapTxdName` is set before `SetNeverGoStatic(false)`; arm64 then stores the pair with one `stp` before
  `m_pControlListNode`.

**Learned / leads for the next pass**
- `ClumpAtomicGtaStreamRead` (ClumpLoad.cpp): the only difference is the `!pAtomic` branch, which targets the shared
  return (`cbz x19, +0xf4`) in the original and the shared `mov x19, xzr` block in ours. Giving that exit its own
  `lifetime.end(a304)` block in the IR (a separate cleanup, not merged with the other `return NULL`s) gives the
  original's bytes exactly. Spellings tried that don't: `status = ...; if (!status)` for both earlier tests (the DWARF
  lists `status`, columns 197:14, 211:19/27, 212:13 fit them, kept out because they change nothing), `return pAtomic;`,
  `if (pAtomic == NULL)`, `if (!(pAtomic = RpAtomicCreate()))`, `status = (pAtomic != NULL)`. The original's columns
  say four-space indentation and an early-return `if (!pAtomic)` at depth 2 (219:13, 225:9).
- `CFont::GetHeight` (and probably `GetTextRect`, `PrintString`, which inline it): the original loads `Details.ScaleY`
  before `RenderState.ScaleY` (swapping the two loads in the optimised IR gives the original exactly). InstCombine
  splits `load (select c, &RS, &D)` into loads in the select's operand order, and every spelling (ternary, `if`/`else`,
  inverted, a local defaulting to `Details`) canonicalises to `select UseRenderState, RS, D`.
- `C3dMarkers::PlaceMarker` (specialfx.cpp): wrapping the body in `if (nType <= 6) { ... } return NULL;` puts the
  null return at the end as in the original and aligns the first 122 instructions (from 38); the `nType == 5 ||
  nType == 6` sine block (3341-3343) is then still placed at the end where the original has it inline. The original's
  columns (3244:7, 3245:13) suggest those lines are one block deeper than ours. Not applied (the function still differs).
- `CPostEffects::UnderWaterRipple`: the loop is a `for (y = 0; y < RwRasterGetHeight(...); y += yoffset)` (the `+=`'s
  conversion is at 7895:58, on the loop's line), but that alone doesn't change the code. The original loads
  `m_snTimeInMilliseconds` once before the loop and again at the latch, and the post-loop `Sin` (7928) has no inlined
  `GetTimeInMilliseconds` (`tools/dwcmp.py` lists it as a moved call): it reuses the loop's last load.
- `CClouds::MovingFogRender`: no order of the six `camUp`/`camRight` phis gives the original (IR permutation search, 720
  orders), and the `if`/`return` spellings of `CPlaceable::GetUp` change nothing; the previous lead (phi order) looks
  wrong. The difference is the order of two spill stores (`[sp, #0x10]` = up.x before `[sp, #0xc]` = up.z).
- `CObject::ObjectDamage`, `ProcessControl`, `CBirds::Render`, `CCoronas::RenderSunReflection`: looked, not solved
  (as the previous journals say).
