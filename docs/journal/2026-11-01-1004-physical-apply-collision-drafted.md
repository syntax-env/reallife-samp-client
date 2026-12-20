# 2026-11-01: Physical.cpp: ApplyCollision(CPhysical*) drafted; vector typing in the collision functions (chunk #128)

**Done:** `wip/Code/Core/Physical.cpp` from 56/66 to 56/67: every function of the unit is now drafted. Nothing new
matches; four drafts are closer.

- `ApplyCollision(CPhysical*)` (7148 bytes, ours 7100; `tools/idiff.py` ratio 0.77) drafted from the binary in
  address order, starting from `ApplySoftCollision(CPhysical*)`'s cases. Its set-up differs: MassMultB is the towed
  vehicle's mass ratio for a vehicle (`m_pVehicleBeingTowed`, 0x4d4), 10 (or 1 for a door) for a ped and forced to 10
  when the ped stands on the other entity; `bPhysicalMovingInfiniteMass` is also set for an attached, non-hanging
  entity (and clears `bThisStandingOnPhysical`); a vehicle/object pair with `bLampPostCollision` zeroes the normal's
  z. The static paths: peds against objects use the uproot limit (< 9999) or fall back to
  `ApplyCollision(CEntity*)`; other entities use `fSmashMult` (3 for bikes) for `ObjectDamage`, uproot on
  `fImpulse > limit || (GetIsStuck() && m_nFlags.bHasHitWall)` (the DWARF has GetIsStuck and no GetHasHitWall there),
  and `m_causesExplosion` decides `bHasExploded` for other objects. The cases add door-physics masses, the
  `bCoorsFrozenByScript` tests and `PED_PUSH_PED_MULT` (`bPushOtherPeds`), `UnsetIsInSafePosition()` before pushing
  the other entity, and `SUPERPOWERCAR_CHEAT` turning off the other vehicle's gravity.
- The first draft was 300 bytes short with equal float arithmetic: the original keeps `vecSpeedA`/`vecSpeedB` in core
  registers (`ldrd` after `GetSpeed`, `vmov` at every use), which needs a by-value use of those locals somewhere.
  Writing the ped/ped case's forces into them (passed to `ApplyMoveForce`) gave the original's typing:
  ratio 0.34 -> 0.77; the same in `ApplySoftCollision(CPhysical*)`: 0.48 -> 0.58 (now 48 bytes over instead of 180
  under). Unverified which local the original reuses (`docs/symptoms/vector-components-in-core-registers-from-a-reuse-as-a-force.md`).
- `ProcessCollisionSectorList` (5428 -> 5380, ratio 0.25 -> 0.28) and `ProcessCollisionSectorList_SimpleCar` (1248 ->
  1236): the frictions zeroed by two assignments, not a chained one, give the original's NEON memset
  (`docs/symptoms/chained-zero-assignment-reloads-the-first-vector.md`). The player-car torque test's columns put
  `TreatAsPlayerForCollisions()` second (the DWARF now matches; no byte change).
- `ApplySoftCollision(CPhysical*)`: the static path's non-object branch comes first (the DWARF's line for the havoc
  stat), the two force locals the DWARF lacks are gone (an inline argument and `vecForceA`).

**Learned:** when a draft is much smaller with the same `vmul`/`vadd`/`vdiv` counts, count `vmov`/`ldrd`: a gap
there is SROA's slice typing (one by-value use types the whole local), not missing logic.

**Next:** the ped/ped `!bInfiniteMass && !bCoorsFrozenByScript` test in `ApplyCollision(CPhysical*)`, which ours
merges with `ApplyMoveForce`'s door/hanging test; `ProcessCollisionSectorList`'s extra `vmov`/`vorr` (some float
local typed as an integer in ours, the reverse of the above); then register choices.
