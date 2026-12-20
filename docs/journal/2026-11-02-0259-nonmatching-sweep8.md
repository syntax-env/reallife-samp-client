# 2026-11-02: nonmatching.csv sweep 8 (from sweep 7's ranked list)

## Done

Continued from `2026-11-02-0201-nonmatching-sweep7.md` (#1260 was open, so `fxEmitter.cpp`, `Fire.cpp` and
`AnimBlendUpdate.cpp` were left alone). Three entries match and left `config/nonmatching.csv` (`make` identical):

- `CTouchInterface::Clear`: two fixes. The first loop's int test is written on the floats it converts to,
  `!(curPos.x == 0.0f && curPos.y == 0.0f)`, before `!invalidDelta`: InstCombine folds the `sitofp` compares into
  int compares only after SimplifyCFG has placed them, which gives the original's x, button, y order with line-0 int
  compares (written as ints, x and y always merged into one `orrs`). The columns agree: with three tabs the button
  test's 119 is the `!` of `!invalidDelta` after a 39-character `!(curPos.x == 0.0f && curPos.y == 0.0f)` (both `y`
  terms are one column off, as sweep 6 saw). The release loop's if/else-if pair with identical bodies is one
  condition: `... == GetInitialTouchWidget(ndxTouch) && (CoordsAreInsideWidget(...) == true || m_nFlags & 0x100)`
  (the flag test's `tst` carries line 1131's first column, the `cmp r0, #1` is the split `or`). New symptom
  `int-test-written-on-the-converted-float.md`. `invalidDelta`'s `DW_AT_const_value 0` turned out to be ours too.
- `CAEAudioEnvironment::GetDopplerRelativeFrequency`: three fixes. The early-out terms are ordered call, scale,
  distance, time: the time test compares two parameters (two loads before SROA), so the first SimplifyCFG can't fold
  it; with it last, the other terms fold into the call's block early, the time test after mem2reg, and Reassociate
  puts the call's compare last as in the original (new symptom `two-load-or-term-merges-late.md`). The clamps are
  `MIN`/`MAX` (dwcmp `calls-extra`), and each arm returns `340.0f / (v + 340.0f)` itself (the line-0 shared tail;
  new symptom `min-max-arms-with-a-return-each.md`).
- `CPad::GetHandBrake`: the override test is `type != BMX && !bIsFrontWheelDrive && fVehicleSpeed == 0.0f`
  (SimplifyCFG pairs the first two terms, Reassociate only orders each pair; new symptom
  `and-tree-order-from-fold-order.md`). **Logic fix:** the speed divisor is `0.00555556f` (`GAME_VELOCITY_CONST`,
  literal `0x3bb60b6a`), not `0.0055555557f` (`0x3bb60b61`); the graft had been hiding it.

Kept without a match (dwcmp cleaner, `make` identical; notes updated):

- `CMonsterTruck::ProcessEntityCollision`: the DWARF's block around the locals (`+0x28..+0x27a`) is a bare block
  now. The line table has the ratio test first (`595:7`/`595:29`, the `&&` starting line 596 at column 4), and with
  it the tests come out in the original's order but 2 bytes longer (register allocation keeps `this + 0x1c` in lr
  and spills `this`; the original the reverse). Left flag-first for the same size.
- `CPedGeometryAnalyser::GetIsLineOfSightClear`: `bIntersection`, `bStartIsInside`, `bEndIsInside` initialised
  `true` (their `DW_AT_const_value 1`), `i` at function scope, `return !bIntersection` (the original returns 0):
  dwcmp clean, code unchanged. The `wt + v1` operand order: Reassociate caps arithmetic ranks at the block's base
  rank and ranks a load above it, so v1 (in memory, IntersectRay takes it by reference) loaded in the branch always
  sorts after `wt`; the original's v1 operands must come from an earlier block.

## Tried, no match

- `CGarage::TidyUpGarageClose` (looked only): the original's `cmp r0, #1; bne` on the `IsEntityTouching3D` call is
  what SelectionDAG emits for an `i1` that is an operand of a merged `and`/`or` (`FindMergedConditions` compares it
  with true); a plain branch on the call gives `cmp #0`. So in the original the call's test was merged with another
  term (by a late SimplifyCFG). Not pursued further.

## Next: the remaining entries ranked

1. `FxEmitterBP_c::RenderHeatHaze` (0.970, free once #1260 merged; sweep 7's notes).
2. `CGarage::TidyUpGarageClose`: find the term the call's `i1` was merged with (above).
3. `CMonsterTruck::ProcessEntityCollision` (ratio first is 2 bytes longer: register allocation only), and
   `CPedGeometryAnalyser::GetIsLineOfSightClear` (where v1's operands come from).
4. The function-scope statics: `CTaskSimplePlayerOnFoot::ProcessPlayerWeapon`, `CCustomCarEnvMapPipeline::CustomPipeRenderCB`.
5. `CPlayerPed::ProcessControl` (block placement tie), `RQ_Command_rqSelectShader`, `KeyboardControlsScreen`,
   `CWeather::AddRain`, `RtTileRender`, `CShadows::StoreShadowForVehicle`.

**Correction (2026-11-03):** The conclusion that the line-of-sight routine's `v1`
operands must come from an earlier block was too strong. Recomputing the plane
distance in `t` makes `wt` depend on fresh loads and rank after `v1`; GVN merges
the repeated expression later. Both branches now match. See
[the matching investigation](2026-11-03-1044-pedgeometry-los-match.md).
