# FAKEMATCH cleanup round 3: PedIntelligence, PedGroup, EventHandler, Ped

Batch: #1126, #1127 (PedIntelligence.cpp), #1422, #1268 (PedGroup.cpp), #995 (EventHandler.cpp), #1319 (Ped.cpp).
arm64 oracle first, then the IR (docs/decompiling.md §5). No FAKEMATCH removed; one closer to the evidence.

## Done

- #995 `ComputeVehiclePotentialCollisionResponse`: the chance chain's `else { return; }` is now no `else` and
  `if (fCentreWidth < 0.0f) return;` after the chain. The four chances' location lists now equal the original's
  (initial constant to the function's end; `else return;` gave register entries after the join), the test leaves no
  rows (the original has none in 4164-4169), and the function still matches armv7 and arm64. The FakeRefGet
  stand-in for fDiveChance stays (without it: 0.998, randNum/fDiveChance s0/s2 swapped on armv7, arm64 also differs).
  Symptom: `docs/symptoms/location-lists-show-jumpthreading-phis.md`.

## Learned (arm64 checks; nothing else changed in the source)

- #1127 `TestPedStuck`: the natural `else m_nStuck = 1;` is 4 bytes short on arm64 too (2140 vs 2144); the goto form
  matches both. So the difference is in the IR (block order), not armv7's allocation. In the natural form's IR the
  join (the `m_nStuck == 0` test) has 9 predecessors, 5 of them conditional, so SimplifyCFG's sinking can't be what
  merged the original's stores. The original's `movs r0, #1` has a line-0 row (ours: the store's line), i.e. the
  constant probably comes from a phi copy or an unlocated instruction, not a plain `store i16 1` with a location.
- #1422 `ComputeResponseLeaderExitedCar`: without the redundant `if (pVeh)` arm64 is 856 bytes against 788 (an
  extra, un-merged copy of a 17-instruction call sequence), so arm64 also tells the forms apart, more plainly than
  armv7's spill order. The FAKEMATCH form matches arm64.
- #1268 PedGroup's .bss: arm64's order is the same as armv7's (ms_groups, then the allocators): no new handle.
- #1319 `PositionAnyPedOutOfCollision`: the natural form (no `CVector(...)` copy) matches arm64 (672 bytes) and not
  armv7: an armv7-only tie, as the source comment's phi-order analysis said. In the optimised IR the only difference
  is the loop header's float phi position among the undef-initialised phis.
- #1126 `ScanForCollisionEvents`: nothing new beyond the source comment (arm64 was already checked by #1469).

## Next

- #995: what the dead `if (!bAchieveHeading)` body was (a use of fDiveChance by reference that is gone by the
  second SROA).
- #1127: `-print-after-all` on both forms to see which pass creates the original's line-0 `movs #1`.
