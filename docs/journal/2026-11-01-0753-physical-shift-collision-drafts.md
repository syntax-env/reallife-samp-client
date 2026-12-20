# 2026-11-01: Physical.cpp: ProcessShiftSectorList matches; ProcessCollision, ApplySpeed, PositionAttachedEntity drafted (chunk #128)

**Done:** `wip/Code/Core/Physical.cpp` from 55/60 (#1045) to 56/64.

- `ProcessShiftSectorList` (1240 bytes) drafted from the binary and matching. The four lists come from a
  `while (count--)` switch with its cases written in ascending order (buildings, vehicles, peds, objects): the
  descending order swapped the spill slots of the hoisted `&rsector` list addresses. A lone `add sl, sl, #4` at line
  5112 (column 8, two tabs) after the node loop is a `pList++;` that the switch overwrites (its only effect is the
  switch's default edge); the symptom file `pointer-increment-left-for-a-switch-default.md`. The hit-wall test is
  `(!GetHasHitWall() || bTreatAsBuilding)`: both operand orders put the `||` at column 25, and only this one or-folds
  (`orrs`). `SetScanCode` and the collision loop sit in `if (!bSwitchOffCol && !bSkipTest) { ... }` (five tabs, the
  `!` columns 9 and 27), not after a `continue`. The flyer test skips entities when the status is neither
  STATUS_PLAYER nor STATUS_PLAYER_REMOTE (`(status | 8) == 8` branches past the call): my first draft had it
  inverted. SHIFT_DEPTH_MULT and the other tweak constants are function-scope `static const float`s (the DWARF lists
  them at function level with no location, between block-local variables).
- `ProcessCollision` (1712 bytes) drafted: byte-identical except its tail call to `RemoveAndAdd`, whose offset
  depends on `ApplySpeed`'s size. `switch (GetStatus())` with STATUS_SIMPLE (the inlined `CheckCollision_SimpleCar`)
  and STATUS_GHOST (wheel lines against `CCarCtrl::FindGhostRoadHeight`); the pre-check at full speed, the
  `nNumChecks` steps and the trailer/bike/car wheel-ratio resets. `CTimer::SetTimeStep` clamps to 0.00001f
  (`Timer.h:91` in the original; `src/Code/Core/Timer.h` updated, no other user).
- `ApplySpeed` (2068 bytes, ours 2052) drafted: snooker-table physics (crossing times, cushion bounce or pocket,
  cushion friction and the audio event 1016) and door limits. `fHitSpeed` starts at 0 (its location list), so a
  frame with no crossing skips the friction block.
- `PositionAttachedEntity` (2700 bytes, ours 2648) drafted from the binary (quaternion, bike lean matrix, forklift
  fork node, hanging physics, auto-detach conditions).

**Learned:** bool flags assigned in a branch can still show `DW_AT_const_value` of their initial value in the DWARF
(`bTreatAsBuilding`, `bXLongEdge`): the phi's DBG_VALUE is lost, so a const location doesn't prove the flag is never
assigned; check the columns (16-character names at the `||`) before dropping it.

**Next:** `ApplySpeed`'s first crossing test (the original and-folds `pos > max && speed > 0`, ours tests the speed
first), then `PositionAttachedEntity`, then the three undrafted functions: `ProcessCollisionSectorList` (lines
4205-4884), `ApplySoftCollision(CPhysical*)` and `ApplyCollision(CPhysical*)`.
