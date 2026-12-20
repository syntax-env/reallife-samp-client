# 2026-11-01: Physical.cpp: both ApplyFriction overloads match; ApplyCollisionAlt and the SimpleCar sector list drafted (chunk #128)

**Done:** `wip/Code/Core/Physical.cpp` from 53/56 to 55/60 (stacked on #1039).

- `ApplyFriction(float, CColPoint &)` (1148 bytes) matches. Ped physics: speed along the surface from
  `m_vecMoveSpeed` only, `float fImpulseMagnitude = -fSpeedAlongSurface;` `fAdhesiveLimit *= CTimer::GetTimeStep() /
  m_fMass;` (the `*=` column), clamped `if (fImpulseMagnitude < -fAdhesiveLimit)`, `vecForce.z = 0` and added to
  `m_vecMoveFriction`. Rigid: `-fSpeedAlongSurface * fMass` (the `*` column, 3846:50) clamped the same way, then
  `ApplyFrictionForce`, and sparks (the DWARF's `const float` TWEAK_ locals, constant-valued locations) when the
  speed is over 0.1, surface B has a friction effect and surface A sparks or this is a vehicle, except a BMX with a
  driver lying flat (`|normal . right| < 0.8667`). The ped block returns inside its `if` and then `return false;`,
  the rigid one falls through to a final `return true;`: other return shapes leave the ped block's `movs r0, #1`
  scheduled early instead of tail-merged with the rigid one.
- `ApplyFriction(CPhysical *, float, CColPoint &)` (2576 bytes) matches: four cases (both peds, ped and rigid each
  way, both rigid), each `Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb)` from the columns and
  `fImpulseMagnitude = (Vcog - V) * M`; each case `if (Va - Vcog > 0.0f) { ...; return true; } return false;`. The
  side-limit bound is the float 0x3e10cb2a, one ulp above the nearest float to 0.1414 (written `0.14140001f`, with a
  comment). TEST_FRICTION_SIDE_LIMIT_SPEED has no location: unused, value unknown.
- `ApplyCollisionAlt` (1664 bytes) drafted, same size: the soft collision of an attached physical, the moving-
  component speed (`AddMovingCollisionSpeed`, vtable 50), and the less-bouncy cases from `nMaybeDoLessBouncyCollision`'s
  location list (object 1, upside-down vehicle 2, bike 3, boat 4). The object case's -0.98 impulse is overwritten by
  the elasticity one (the original's logic: its dead store survives, LLVM 5's DSE is block-local). Left: the greedy
  allocator's choice between the 1.0 constant and fMass (S16/S18), and the ped call's argument schedule.
- `ProcessCollisionSectorList_SimpleCar` (1204 bytes) drafted from the binary, +44 bytes: the logic is checked
  branch by branch; declaring pNode in the node loop's `for` (the DWARF's block for it) took 64 bytes off, and pList
  starts NULL (`movs r1, #0`). Left: ours hoists the friction members' addresses to the entry.

**Learned:** the negated clamp (symptom file `negated-clamp-keeps-a-select.md`): InstCombine's fneg-fcmp fold drops
the compare's fast-math flags, so the select isn't turned into `vmin`/`vmax`.

**Next:** `ProcessCollisionSectorList_SimpleCar`'s shape (what keeps the GOT loads in the loops), then ApplySpeed,
ProcessCollision, ApplyCollision(CPhysical *), ApplySoftCollision(CPhysical *), ProcessCollisionSectorList,
ProcessShiftSectorList and PositionAttachedEntity.
