# 2026-10-30: PostEffects second pass (#73)

## Done

- `wip/Code/Renderer/PostEffects.cpp` stays in `wip/` at 33 of 45 functions, but two more functions now have the
  original's code byte for byte except their tail call, whose offset depends on the sizes of the functions between
  it and its target: `CPostEffects::SpeedFX` (was 984 bytes against 1024) and `CPostEffects::InfraredVision` (504
  against 512). They will count once `Render`, `MobileRender`, `HeatHazeFX` and `Radiosity` match. Seven functions
  are now in that state.
- No FAKEMATCH: both fixes follow the DWARF (locals' constant values and locations, the line table's columns).

## Learned

- **The DWARF's locals told SpeedFX's source.** `fShakeTweak` has `DW_AT_const_value` 250.0f, and `fShakeRange` is
  in the register that holds `speedFXShake / 250`, so the source is `float fShakeTweak = 250.0f; float fShakeRange =
  speedFXShake / fShakeTweak; float fShakeRangeU = fShakeRange * ms_imf.fFrontBufferU2;` (line 6376's columns put
  the `*` at 37 and the member at 46). Written that way, with `fU1Rand` and the others initialised to `0.0f` at
  their declarations, the SLP vectoriser pairs the two shake random numbers (`vmov.32 d10[0]`, `vcvt.f32.s32 d16`)
  as in the original. `bDrawFXAsStrips` (const 1) and `numStrips` (const 1) are constants too, and setting
  `bLeftView`/`bRightView` from `false` with an `if` each fixed the loop's register assignment.
  Symptom: `docs/symptoms/const-value-locals-enable-slp.md`.
- **The shift loop's increments come last.** The original initialises `fv2uShift = -fShiftU` and so on (lines
  6403/6406 have code at column 21, the unary minus) and adds the steps after `DrawQuad` (lines 6493-6500). The
  left/right zeroing is two `if`s (lines 6413 and 6435): SimplifyCFG merges their common zeroing into selects on
  `(dir - 1) < 2`.
- **InfraredVision:** `pDrawBuffer` has no location in the DWARF, so the original never assigned it; the loop passes
  `ms_imf.pRasterDrawBuffer` straight to `DrawQuad` (line 4034), after `DrawQuadSetUVs` (line 4014). `n` is in
  `d0` as `(float)i` and `m` in `d8` as `shift`, so the loop reads `float n = i; float m = shift;` and
  `DrawQuad(-m * n, -m * n, m * n * 2.0f + RsGlobal.screenWidth, ...)`. `uShift`/`vShift` hold `shift` in lanes 1-2
  and 2-3 (unconfirmed what the negative lanes were; nothing reads them).
- **Render's clamps** (`docs/decompiling.md` has no row for this yet, since the source is still unknown): the
  original's three compares per colour are `MAX(MIN(x, 255), 0)` with double evaluation, jump-threaded. The first
  JumpThreading routes `x >= 255` past the `> 0` test straight to the second `MIN` (a select), which only happens
  when the `MIN` in the condition is still a branch and phi after the first SimplifyCFG. Ours folds it to a select
  there because its `x` arm is empty. An identity inline function in that arm (inlined only later, then CSE'd away
  without leaving DWARF) reproduces the original's clamp exactly (Render 3580 to 3636 bytes, MobileRender 3208 to
  3268). It isn't committed: what the original had there is unknown. Confirmed with IR edits: the branchy final
  shape is `br (or (x >= 255), (x > 0))` plus a 3-entry phi, which the backend splits into the two branches.
- **Render stores col/col2 twice:** lines 2711-2716 (MobileRender 3222-3227) store the six clamped components again
  after 14 lines with no code (columns put them at two tabs, like the clamps). Self-assignments, casts, `MIN`,
  `CMaths::Min/Max/Clamp` and identity inlines are all removed before DSE, so the second stores must hold a value
  that only GVN proves equal. Not solved.
- `prefsMultiplier` is the constant 1.0f for all of `Render`, and line 2688's columns read
  `multiplier = m_colour1Multiplier * extraMultiplier`.

## Next

- Render: find the source of the clamp's `x` arm and of the re-stores (lines 2697-2716); then the cold
  `FindPlayerSpeed().Magnitude()` block (lines 2821/2823: `if (!CCutsceneMgr::IsCutsceneRunning())` at three tabs,
  the call at four).
- HeatHazeFX: the DWARF says `bStencil` is the constant `true` and the mask-mode block has `debugR/G/B` locals
  (255, 0, 0); the particle loop's difference is register allocation.
- ImmediateModeFilterStuffInitialize: the DWARF has `fScreenSizeX/Y` and `iScreenSizeX/Y` locals the draft lacks;
  adding them didn't change the scheduling difference.
