# 2026-11-02: nonmatching.csv sweep 11 (Events, EventHandler, FrontEnd, ModelInfo, Renderer, Text rows)

## Done

Triage (`idiff.py -m -l`, `dwcmp.py --loclists --scopes`) of the 17 rows of #1207-#1225 and #1233. Two entries match
and left `config/nonmatching.csv` (`make` identical), and two logic fixes:

- `CCustomRoadsignMgr::CreateRoadsignAtomicA` (#1219, its object's last row): dwcmp showed `TRANS_Y` as a `const
  float` of -0.5 in the original and `trans` initialised at its declaration. Written that way (`RwV3d trans =
  {fRsWidth * -0.5f, 0.0f, 0.0f}; const float TRANS_Y = -0.5f;`, the switches assigning `trans.y`, case 1
  `LineHeight * TRANS_Y`) it matches; `vtab` is an aggregate initialiser (its constant pieces in the DWARF) and the
  prelit colour loop is written out (the DWARF has no `k`). New symptom `const-local-in-the-dwarf-is-not-the-switch-result.md`.
- `CVehicleModelInfo::PreprocessHierarchy` (#1214, last row): the 8-byte frame difference is `pAtomics`' slot being
  8-aligned: `RpAtomic *pAtomics[2] = {NULL, NULL};` (a `memset`, which ARM's CodeGenPrepare aligns to 8) instead of
  `pAtomics[0] = pAtomics[1] = NULL;`; the DWARF's `[no location]` for `pAtomics` agrees. New symptom
  `aggregate-initialised-array-gets-an-8-aligned-slot.md`. `DOUBLE_WHEEL_POS_MULT` is a function-scope static (the
  DWARF puts it at function scope with no location: `unused-block-locals-at-function-scope-are-statics.md`).
  **Logic fix:** once the function was compiled rather than grafted, `make` found one GOT literal different: the
  clone branch (`pParentCloneAtomic`, flag 0x200000) sets `CVisibilityPlugins::RenderWheelAtomicCB`, not
  `AtomicDefaultRenderCallBack`. funcdiff ignores it and the graft from `nonmatching.csv` had hidden it.
- `CGlass::GeneratePanesForWindow` (#1222, row stays): **logic fix**: the pane's forward vector is
  `CrossProduct(GetRight(), GetUp())`, not `(GetUp(), GetRight())` (the note's "Right/Up row pointers swap r1/r2" was
  the argument order). Left: the two `Translate - CollisionPoint` subtractions compute y before x (the optimised IR has
  x first in both: a pre-RA scheduling difference).
- `CEventHandler::ComputeEventResponseTask` (#1208, row stays): the inlined `ComputePedThreatBadlyLitResponse` is
  dwcmp-clean now (an early `if (!pAcquaintancePed) return;`, since the DWARF has all its locals at function
  scope; the DWARF's unused `const int iSpotTime = GetTimeSpotted()`, inline in `Events.h`; a `const` event pointer); no code
  change. Every instruction of the big function aligns: only the layout of the tail-call blocks of cases 42 and 43
  differs (the original's second ascending run of case blocks holds 42, ours 43; see the row's note).

## Learned

- `CBirds::Update`'s one commuted `vmul` is Reassociate's `canonicalizeOperands` (from `-print-after-all` with
  `tools/cc-debug.sh`): in the join block after the `bCircle` if, memory-dependent instructions are ranked in order
  (the `ms_fTimeStep` load, DesiredSpeed x/y/z, Speed x/y/z) and `1 - SpeedChange` ranks 5 above the timestep load,
  so only the z product is swapped. The original needs one memory-dependent instruction fewer before the Speed.z load
  or one more step in SpeedChange's chain. The line table shows another loop shape (884 `if (bActive)`, 886 a
  compare at column 4, perhaps `switch (Activity)`, 911 the time test at column 10). Not resolved; the note says it.
- `CPedDamageResponseCalculator::ComputeDamageResponse` (Events.cpp): the inlined `CPedDamageResponse` constructor's
  stores all carry `Events.h:616:44` in the original; a `memset` constructor gives the same code as ours, so the
  store order there is scheduling, not the constructor's form.
- The rest (sprite2d, HoldEffect, Telemetry, Shadows, KeyboardControlsScreen, WidgetMissionTimers, occlusion,
  streaming, text) showed no DWARF lead in the triage (dwcmp clean or only the known differences).

## Next

- `CGlass::GeneratePanesForWindow`: the subtraction order (one schedule difference left).
- `CBirds::Update`: find what removes one rank before the Speed.z load (the loop's other shape at 884-911 first).
- `CEventHandler::ComputeEventResponseTask`: why case 42's block joins the late run in the original.
