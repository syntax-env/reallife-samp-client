# 2026-11-06: Object.cpp's closing pass (#1614)

**Done**
- `SpecialEntityCalcCollisionSteps` restructured to its DWARF and line table, both builds identical: `uint8 nNumChecks
  = 1;` set by every branch and returned once at the end (the original's `ret` has column 2 on line 1353, a statement
  at one tab, where several `return`s would give the closing brace); the door case reuses `fStepDist`/`fStepDistSqr`
  for its extents (`fStepDist = MAX(` at 1284:15, `fStepDistSqr = MIN(` at 1285:18); the lamp post and default cases
  each keep their own `< 0.09f` test and `Ceil` (BranchFolding merges them: the shared compare and `Sqrt` are line 0);
  the stealable case's `if`s for the smallest dimension, `fMinDimension *= TEST_STEALABLE_SPEED_LIMIT_MULT` (the `*=`
  at 1337:18) and `if((fStepDistSqr = ...) < fMinDimension * fMinDimension)` (1339:8/53/75/115).
- `ProcessControl` tests `!GetIsStuck() && !GetIsStatic()`: with that order the inlined `GetIsStuck` owns the merged
  flags load, as in the original's DWARF; the other order gives it to `GetIsStatic` (same bytes).
- Pool.h's `SetNotFreeAt` has the DWARF's unused `bool FreeIndexSet = false;` and no `slot` local (every pool user
  rebuilt; both builds identical).

**Learned**
- A function-scope `static` the optimiser folds away is a `DW_TAG_variable` with no location **at function scope even
  when it's declared in a nested block** (its DWARF scope is the function, as for a static's decl context), so
  `dwcmp --scopes` reports a plain local in the block as `scope!` against "depth 0 (function)" with no location. That
  was every one of Object.cpp's "constants at function scope" (the door spring limits, `PreRender`'s `scale`,
  `TEST_STEALABLE_SPEED_LIMIT_MULT`).
- **The order of a CU's enum list is the order clang created the types**: top-level functions in source order, then
  the deferred inline bodies. Adding `(void)(x == LEVEL_GENERIC);` to `Init` put `eLevelName` fourth in our list;
  the original has it last, after Entity.h's anonymous `ENTITY_TYPE_*` enum, which our build also creates only when
  it emits the deferred `GetIsType*` bodies. So the original's `LEVEL_*` use is in an inline function emitted late,
  not in Object.cpp's own code. Five original CUs have `eLevelName` unreferenced: gamelogic, PedModelInfo,
  AEPedSpeechAudioEntity (all three name a level in our source), Object and Weapon (`ms_PelletTestCol.m_level = 0` is
  probably `LEVEL_GENERIC`, **unconfirmed**).
- The original's `CVector(float, float, float)` names its parameters `x`, `y`, `z` (Vector.h:22); ours `X`, `Y`, `Z`.
  dwcmp doesn't compare inlined callees' parameter names; a diff of the `DW_AT_abstract_origin` names of both CUs
  found it (and the constructor's `CreateRWObject`).

**Next**
- Vector.h's constructor parameter names (shared header, every unit).
