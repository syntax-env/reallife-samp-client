# 2026-10-30: Code/Objects/Object.cpp second pass (#146)

**Done:** `wip/Code/Objects/Object.cpp` went from 45 to 56 of 57 matching functions. Matched: Render,
TryToFreeUpTempObjects (and its inlined copies in both Create), PreRender, ObjectFireDamage, ObjectDamage,
SpecialEntityPreCollisionStuff, ProcessSamSiteBehaviour, ProcessControlLogic, ProcessTrainCrossingBehaviour (with
SetMatrixForTrainCrossing), SpecialEntityCalcCollisionSteps and LockDoor (its branch only followed the others'
sizes). Only ProcessControl is left, 4 bytes over through register allocation; the unit stays in `wip/`.

**Learned** (each from the line table's columns or the DWARF, the new symptom files have the details):

- Render: `&&` operand order (`... && ObjectCreatedBy == TEMP_OBJECT && bParentIsACar`), from the second `&&`'s
  column (`docs/symptoms/and-order-from-the-load-block.md`).
- TryToFreeUpTempObjects: `pObj` declared first, at the top (its DWARF line), plus `IsVisible() == false`.
- PreRender: `m_nModelIndex` directly (no inlined GetModelIndex in the DWARF), which gives the original's `ldrh`.
- ObjectDamage had three locals the draft lacked (`nFrameGen` unused, `nForceSwitch` always false and tested in the
  big condition, `int32 fxSystemHitType` as the "did something" flag) and `bool8 hasExploded` for TryToExplode's
  result. The `switch` cases are in the order 200/202, 1, 20, 21 (their lines), `bIsVisible` is cleared before
  `bUsesCollision` (columns), and `SetIgnoresExplosions` comes right after `bIsStatic` (its call line), as in
  ObjectFireDamage.
- Brace-initialised `RwV3d vel = {...}` and field-by-field matrix rows give `ldm`; struct copies give `vldr d16`
  (`brace-initialised-vector-copies-with-ldm.md`).
- ProcessSamSiteBehaviour: the draft's target filter was inverted. The original drops the target in two separate
  `if`s (below the site by 2 units, or `y > 2100`), then tests `pPotentialTarget`; the `ABS` macro, not CMaths::Abs
  (no inlined call; the macro's column).
- ProcessControlLogic: the rope Z offset is `m_fWinchHeight * m_RopeLength - ...` (a missing multiply).
- SpecialEntityPreCollisionStuff: `CVector vecCentre = max - min; vecCentre = GetMatrix() * vecCentre;`
  (`operand-temporary-was-the-local.md`).
- SpecialEntityCalcCollisionSteps: each branch ends with its own copy of the step count and return; the compiler
  tail-merges them (`merged-tail-with-a-load-in-each-branch.md`).

**Next:** ProcessControl. The first difference is bIsAnimated in r6 instead of r5 (the original reuses pModelInfo's
register), which changes the ApplyTurnForce argument copy (`ldm r6, {r0, r5, r6}`) and a few later scratch
registers. Rewriting how bIsAnimated is computed (`= GetRwObject() != NULL`, one bool expression, `!= NULL`) changed
nothing; look at statement order or locals elsewhere in the function (the door-physics block's constants at lines
727-729) for what shifts the allocation.
