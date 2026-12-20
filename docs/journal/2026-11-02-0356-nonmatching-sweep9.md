# 2026-11-02: nonmatching.csv sweep 9 (from sweep 8's ranked list, outside RWMBR/, Task/, Vehicles/, Peds/)

## Done

Continued from `2026-11-02-0259-nonmatching-sweep8.md`, skipping `RWMBR/`, `Code/Task/`, `Code/Vehicles/` and
`Code/Peds/` (other sweeps). Both of `garages.cpp`'s entries match and left `config/nonmatching.csv` (`make`
identical):

- `CGarage::TidyUpGarageClose`: sweep 8 read the call's `cmp r0, #1; bne` as a merged `and`/`or` operand. It isn't:
  the optimised IR is the same as ours but for its block order. SelectionDAG builds every `br i1 %c` as `%c == true`
  and inverts it when the true successor is the next IR block, so the original had the call's `then` block next,
  ours the loop's backedge block. LoopSimplify puts `while.cond.backedge` after the oldest predecessor of the loop
  condition, and what SimplifyCFG folds into it first decides that. A `continue;` after `delete pVeh;` (the original
  has one line between `delete` at 4941 and the function's `}` at 4947 that its four closing braces don't need)
  makes the remove block's edge the oldest. Empty `else {}`s on either `if` give the same code but three lines each.
  New symptom `bool-call-cmp1-from-the-loop-backedge-block-placement.md`. (Merging the call into the outer `if`'s
  condition also matches but contradicts the line table: the call's `cmp` has no row of its own, the status test's
  branch carries the condition's start column.)
- `CGarage::FindDoorsWithGarage`: the `else if` tests `*ppDoor2 == NULL` first. Line 5229's load and `cbz` sit at
  the condition's start (column 16) and the float compare at the `||` (column 32), as the first operand of a merged
  `||` gets the operator's column; the code still compares the floats first. With `*ppDoor2 == NULL ||` the `||` is
  17 columns on, not 16, so the exact spelling is **unconfirmed**.

Kept without a match (dwcmp cleaner, `make` identical; notes updated):

- `CWeather::AddRain`: the DWARF has a bare block from line 1270 (the `rainAlpha` updates) to the end holding
  `fxMults` and `RoughPos`, and `rainAlphaMult` at function scope with no location (a block-scope static, as in
  `unused-block-locals-at-function-scope-are-statics.md`): both in, the code unchanged. What's left: `Splash_Num`'s
  `fptosi` is sunk into the outer loop's preheader by the InstCombine after loop rotation (with its `fmul`), where
  the original keeps it before the guard; the original also has no location for `Splash_Num` (or `RoughPos`). A
  second use at that InstCombine would explain both, not found.
- `CCustomCarEnvMapPipeline::CustomPipeRenderCB`: `i` is a block-scope static (DWARF: function scope, line 678, no
  location). `useEnvMap`'s original location list is two constants at the merge before line 618, and line 606's
  columns put `(matPassMask & 3)` first (the `movne` at 20, the `&` at 32) and the `and` with `allowReflections` at
  85: the initialiser is spelled differently from ours. `= false; if (...) = true;`, `?:`, the term orders and `&`
  didn't change the code.

## Tried, no match

- `FxEmitterBP_c::RenderHeatHaze` (#1206): the first inlined RenderBegin. The original keeps `pRaster` in r10 (a
  copy in r6 for the compare) and spills it only in the loop preheader (`[sp, #0xc0]`), with the new raster at
  `[sp, #0xbc]`; ours spills it at once and the pre-RA schedule of the RenderBegin stores already differs (ours loads
  `g_pMatrix`'s GOT entry before `g_pRaster`'s). The raster-change block's statement orders (RenderBegin on
  `pNewRaster`, the assignment before or after) change nothing (ratio 0.970 every time).
- `CBirds::Update`: the DWARF's `CamPos` (line 876, unused) and `CandidateCoors, DesiredSpeed` in that order don't
  move the commuted z product.

## Next: the remaining entries in this scope, ranked

1. `CWeather::AddRain`: find what kept `Splash_Num`'s conversion before the outer loop's guard (above;
   `-mllvm -print-after-all` shows it sinking at the loop pipeline's InstCombine).
2. `CCustomCarEnvMapPipeline::CustomPipeRenderCB`: line 606's spelling (columns above); a 65-column initialiser
   starting `(matPassMask & 3)`.
3. `FxEmitterBP_c::RenderHeatHaze`: the pre-RA schedule of the first RenderBegin (compare the DAGs,
   `-debug-only=isel`), then the spill.
4. `CEventHandler::ComputeEventResponseTask` (dwcmp: the inlined `ComputePedThreatBadlyLitResponse` lacks the
   DWARF's `iSpotTime`), `NvFOpen` (the inlined `NvAPKOpen` lacks `file` and `newPath`, and the original calls it
   at line 91, ours at 68: its shape differs), `CBirds::Update`.
5. Register allocation and scheduling only: `CShadows::StoreShadowForVehicle`, `CTheZones::FillZonesWithGangColours`,
   `CGlass::GeneratePanesForWindow`, `KeyboardControlsScreen`, `CWidgetMissionTimers::Draw`,
   `CSprite2d::SetVertices`; literal-pool order only: `ServiceAmbientGunFire`, `ProcessMissionAudioEvent`.
