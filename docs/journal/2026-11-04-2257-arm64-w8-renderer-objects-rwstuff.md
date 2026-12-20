# 2026-11-04: arm64 wave 8, Renderer, Objects and RwStuff (#1874, #1797, #1801, #1870; #1799, #1802 looked at)

#1795 (Coronas) was claimed by the maintainer, so I left it; #1793 (2dEffect, birds) and #1794 (clouds) were matched on
main meanwhile (#2017, #2015).

**Done** (armv7 `make` identical, `make ARCH=arm64` identical)
- `ClumpLoad.cpp` and `Shadows.cpp` link from source on arm64 (rows dropped from `config/nonmatching-arm64.csv`).
  Functions matching on arm64 (`funcdiff.py`) in the batch's ten remaining units: 347 -> 355 of 364 (ClumpLoad 5 -> 6/6,
  font 58 -> 61/62, Shadows 36 -> 39/39, Object 55 -> 56/57). armv7 unchanged (all match).
- `ClumpAtomicGtaStreamRead`: the final `return pAtomic;` is inside the block that declares `a304`. The `!pAtomic`
  exit then gets its own lifetime-end cleanup (the lead from the last pass) and AArch64's redundant-copy elimination
  drops its `mov x19, xzr` (`docs/symptoms/arm64-shared-null-return-keeps-a-zeroing-move.md`).
- `CFont::GetHeight`: the two branches write `ComputeHeight`'s expression out (`X * 2.0f + X * 32.0f / 2.0f`) instead
  of calling it. Evidence: the original's DWARF has no inlined `ComputeHeight`, and the arithmetic after the `csel` has
  no line rows of its own (each branch's copy, merged). With the calls, SimplifyCFG sinks them before inlining and
  InstCombine splits the address `select` in RenderState, Details order
  (`docs/symptoms/arm64-branch-arithmetic-without-line-rows-is-written-out.md`).
- `CFont::GetTextRect` (and `PrintString`, which inlines it): `y + NumberLines * GetHeight(false) + 4.0f`. Moving the
  `uitofp` of `NumberLines` before the inlined arithmetic in the IR matched exactly, and this order gives it. The
  columns (1806:24 for the conversion) don't pin the spelling: unconfirmed.
- `CShadows::StoreRealTimeShadow`: `Int16 ShadowStrength;` then `if (Dist < MAX * 0.5f) { ShadowStrength =
  GetShadowStrength(); } else { ShadowStrength = GetShadowStrength() * (1.0f - (Dist - MAX * 0.5f) / (MAX * 0.5f)); }`.
  The DWARF declares the local at 1291 and inlines `GetShadowStrength` at 1294; line 1298's columns (conversion 25,
  `*` 57, `-` 65 and 73, `/` 108) fit `CTimeCycle::GetShadowStrength() * (...)` exactly.
- `CShadows::RenderExtraPlayerShadows`: `ShadowLength` and `ShadowWidth` are the full box sizes, halved where they are
  used (`Displace = ShadowLength * 0.5f - ...`, the call arguments `ShadowLength * 0.5f * Forward.x`). The original
  multiplies the length by 0.5 at line 4189 (column 43, `Displace`'s `*`) and the width only at the calls; with the
  halving in the definitions the two inlined `StoreShadowToBeRendered` copies didn't tail-merge (48 bytes).
- `CShadows::StoreShadowForVehicle`: the arguments are `ParamL.x * (ShadowLength * 0.5f)` (the `fmov` of the
  `ParamL` member comes before the shared `* 0.5f` product in the original). Spelling unconfirmed (`ParamL.x *
  ShadowLength * 0.5f` gives other code on both builds).
- `CObject::ObjectDamage`: the other two "break into pieces" cases set `SetIgnoresExplosions(true)` right after
  `m_nFlags.bIsStatic = true`, as the first case does (its lines 1651-1656 show that order). All three then tail-merge
  as in the original, whose line table shows only the first case's lines for that code.

**Left**
- `font`: `GetStringWidth` (the inlined `GetCharacterSizeFromScript`'s `Size[new_font]` address: moving the
  `NonProportionalWidth` GEP before the `x[Character]` one in the IR gives the original's `madd` order, but the `cmp` of
  `proportional` is still scheduled after the two adds; the IR round trip of this function isn't exact either (an
  `fadd` operand swap at 0x498), so check that first). Source spellings tried that change nothing: `if`/`else` with
  braces and returns, an assignment to a local, `if (!proportional)` first, a ternary.
- `Object`: `ProcessControl` (registers, not looked at this pass).
- `PostEffects`: `UnderWaterRipple`. The original's only inlined `GetTimeInMilliseconds` (7897) has its ranges in the
  loop's preheader, and the timer is reloaded at the latch (line 7895:18): the load sat in the loop header before loop
  rotation (rotation copies the header into the preheader). The post-loop `Sin` (7928) reuses the converted value.
  Reading `CTimer::m_snTimeInMilliseconds` directly after the loop changes nothing. `HeatHazeFX` not looked at.
- `specialfx`: `PlaceMarker`. Line 3247:27's `cmp w19, #6; b.hi` looks like a switch's range check (or the previous
  pass's `if (nType <= 6)`); 3244/3245 (`if (nType == 2) fCamRange *= 0.25f;`) are at two tabs, so inside a block
  opened before line 3247. Not tried.
- `Coronas` (#1795, the maintainer's): not touched.

**Learned**
- arm64 IR round trips: pass `-Xclang -emit-llvm-uselists` (plain `-emit-llvm-uselists` is ignored by the driver).
  To move instructions in a cut function, name its numbered values first (a small script that renames `%N` to `%nN`,
  block comments to labels and names the arguments), or the parser rejects the out-of-order numbers.
