# A function-scope local with no location is a folded static

Family: 4.11

**Symptom:** `dwcmp --loclists` reports a local whose original has no location (`original -`) while ours holds a
constant (`=0x3e99999a(0.3f)`, `const=1000`), and `--scopes` often puts the original's at function scope even though
its line is inside an `if`'s block; `tools/locals.py` lists it with the function's statics (low `#N`), with a plain
`float`/`uint32` type (not `const`). The tuning values of `CCamera::StartTransition` (`fTestSyphonPedMoving` and the
rest), `UpdateTargetEntity`'s `USE_BIKE_TRANSITION_SPEED`, `IsItTimeForNewcam`'s `maxTimeForAnyCam`,
`CPhysical::ApplyFriction`'s `TEST_FRICTION_SIDE_LIMIT_*`.

**Try:** `static float NAME = value;` where the draft has `float NAME = value;`. Clang scopes a static local to the
function (its DeclContext), whatever block declares it, and GlobalOpt folds a static nothing writes into its loads
and drops its address, so the DWARF keeps the variable at function scope with no location; the code is the same as
the local's. A `const float` gives no location too but keeps its block and the `const` in its type. One that's
assigned from a call (`theCameraRoughDistToGround` in `Process_DW_PlaneCam1`) isn't this.
