# nonmatching.csv: operand-order entries

## Done

- Went through the `config/nonmatching.csv` entries whose note is about operand order, with
  `-mllvm -debug-only=reassociate` / `-print-before-all` from `tools/cc-debug.sh` to read Reassociate's ranks.
  Two now match and are out of the CSV (`make` identical):
  - `CFallingGlassPane::Update` (`glass.cpp`): the position/speed updates are an `if (bWindScreen) { ... } else
    { ... }` with the constants written in each arm, not `(bWindScreen ? a : b)` factors. The original's line table
    gives every merged instruction the condition's row (185:7) and has the only surviving `GetTimeStep` on the line
    after next; SimplifyCFG's sunk phi of the two constants ranks below the time-step load, a ternary's select above
    it. The axis updates after it are `Matrix.xx += vec.x;` per component (columns 13/20, no inlined `operator+=` in
    the DWARF): dwcmp is now clean.
  - `CEntity::CalculateBBProjection` (`Entity.cpp`): `float OffsetLength1, OffsetLength2, OffsetLength;` and the same
    for the widths. The join block's phi order follows the declarators; `OffsetLength`'s rank (one above its later
    phi) decides whether the `MainVec.x` load is put first. Several permutations match, the DWARF only has the line;
    parts-first on both lines is the one kept.
- Tried without a match (notes left as they were):
  - `CBirds::Update`: ranks confirmed (time-step load +1, the six vector loads +2..+7, `SpeedChange` +5,
    `1 - SpeedChange` +6, so only `Speed.z` outranks it). The original needs one load fewer between the time-step
    load and `Speed.z`, or one before it; ten shapes (where `SpeedChange` is computed, term order, `+=` in two
    statements, the `if` form of the clamp, the negated-scalar trick) don't give it.
  - `CWorld::ProcessLineOfSight`: the pre-loop `YWithThisX` products. The columns show both the pre-loop and the loop
    lines as `vecStart.y + (MACRO(tile + 1) - vecStart.x) * DiCo` with an 18-character macro for the tile's world
    coordinate (`(x - 60) * 50.0f`). DiCo is hoisted above `if (vecEnd.x > vecStart.x)` and its `vecStart.x` load is
    the one the term reuses, so the term always ranks below DiCo; the original needs a later `vecStart.x` load.
  - `CPickups::CreatePickupCoorsCloseToCoors`: in ours `Temp.x`/`Temp.y` are reloaded after the `Temp = StartCoors`
    memcpy but `Temp.z` is forwarded from the `+=` store, so `z*z` ranks below the sum; a `Temp.z` that isn't
    forwarded would tie and give the original's order. `Temp = CVector(...)`, `Temp.z = ... + 0.3f` and hoisting
    `Temp` don't.
  - `CPedGeometryAnalyser::GetIsLineOfSightClear`: `v1` is in memory (its address goes to `IntersectRay`) and is
    reloaded after the `iSide` joins, so it outranks `wt`; ternary or `else`-assigned `iSide`s and `v1 += wt` don't
    help.
  - `CControllerConfigManager::AffectPadFromKeyBoard`: the original loads `n` before `pendingScreen` (LIBArray.h
    row first), so a `pendingScreen`-first `IsActive` is ruled out by the line table too.
  - `CVisibilityPlugins::RenderObjNormalAtomic`, `CPad::GetHandBrake`, `RxLockedPipeUnlock` (also an if-conversion),
    `CBoat::BlowUpCar` (scheduling): looked at, not changed.

## Learned

- Reassociate's ranks, measured: loads and calls (and PHIs) count, `fdiv` does not; a negation adds nothing, a
  compare and a select add one each. `-mllvm -debug-only=reassociate` prints `Calculated Rank[...]` for the computed
  values; the loads' ranks follow from their order in the block.
- Phis are ranked by their position at the top of the join block, so the declaration order of locals assigned in
  every arm can commute a later product (`docs/symptoms/phi-order-sets-a-reassociate-rank.md`).
- A flag-chosen constant written per arm of an `if`/`else` becomes a sunk phi (low rank), a ternary a select (high
  rank); the line table shows the merged arms as the condition's row
  (`docs/symptoms/if-else-arms-merged-into-a-select-ranks-low.md`).
- `CPad::GetHandBrake`'s condition is `FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_BMX && ...` at one tab
  (its `&&` at 2808:64 fits only the default-argument call); not applied, it doesn't change the code.

## Next

- `CBirds::Update` and `CPickups::CreatePickupCoorsCloseToCoors`: find what puts one more load (or one fewer) in the
  rank count; IR surgery on the pre-Reassociate dump (`-print-before-all`) can tell which load before writing source.
- `CWorld::ProcessLineOfSight`: name the tile macro and check whether a call or store between DiCo and the first
  `YWithThisX` (lines 927-933 have no rows) makes the term reload `vecStart.x`.
