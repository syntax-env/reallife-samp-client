# 2026-11-01: Bike's ProcessAI matches; DamageKnockOffRider's skill scaling tail-merged (#185)

## Done

- `CBike::ProcessAI` matches (Bike.cpp 63 of 69). Two fixes: a logic slip (the forward-lean branch's
  `GetFatAndMuscleModifier` takes `STAT_MODIFIER_BIKE_WHEELIE_MULT`, 11, like the backward one, not 13), and case 9
  goes before `STATUS_WRECKED` (`tools/dwcmp.py`: its `MagnitudeSqr`/`SetBrakePedal`/`SetIsHandbrakeOn` are lines
  3531-3539, the wrecked case's setters 3549-3552). The wrecked case's late flag load was the case order.
- `DamageKnockOffRider` (1144 to 1148 bytes against 1180, idiff ratio 0.66 to 0.71): the two skill scalings are
  now one tail as in the original. Line 710's columns give its condition's order
  (`pDriver && GetPedState()==PED_DRIVING && fFallImpulse > 10.0f`), and the quad arm's `fScaledFront *= 0.65f` is
  line 740. Left: an 8-byte larger frame and a spill of the forward vector's x in the original.
- `ProcessEntityCollision` (DWARF only, no code change): `nNoOfCollisions = 0` at its declaration (const 0 from the
  start, listed before `pColData`), `GetIsTypeVehicle() || GetIsTypeObject()` (the `||` at column 38).

## Learned

- `-print-after-all -filter-print-funcs` on DamageKnockOffRider showed why the tails didn't sink:
  `SinkThenElseCodeToEnd` accepts at most one conditional predecessor of the join, and ours had three (two no-driver
  arcs and `CantBeKnockedOffBike == 2`). The original's JumpThreading had threaded the no-driver arcs to the return
  over line 710's `pDriver` test; ours couldn't because SimplifyCFG had merged that test with `fFallImpulse > 10.0f`
  (`docs/symptoms/sinking-needs-one-conditional-arc-into-the-join.md`).
- ProcessEntityCollision's induction-variable swap is not an allocator tie: `-debug-only=regalloc` shows the queue
  order following the IVs' preheader definitions (the same order as the original's) and the stride-12 IV evicting
  `&aOldWheelRatios` from r11 first. What makes the original's evictions differ is open.

## Next

- DamageKnockOffRider: the extra spill (what keeps one more float live in the original after the first dot product).
- ProcessEntityCollision: compare spill weights of the IVs and their interferences (`&aOldWheelRatios`, the
  colpoint pointers) against what the original's assignment implies.
