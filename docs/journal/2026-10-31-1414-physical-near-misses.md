# 2026-10-31: Physical.cpp near-misses (chunk #128)

**Done:** `wip/Code/Core/Physical.cpp` from 46/55 to 51/55 (the constructor's two copies as a FAKEMATCH, #932).

- `ApplySpringDampening` (was -4): the DWARF has no damping-factor local, and the columns (3692:44, 3695:21) say
  `fImpulseMagnitude` starts as `fDampeningScalar*timeStep`, is doubled for extra-heavy objects and clamped, then
  becomes `-fSpeedAlongDirection * fImpulseMagnitude`; the two sign tests are
  `if (fImpulseMagnitude > 0.0f && trueSpeed + fImpulseMagnitude > 0.0f) ... else if (fImpulseMagnitude < 0.0f && ...)`
  on one line each (the `&&` at columns 30 and 35). Matches.
- `Add` (was +4): the range check is `if (out of range) return;` before the loops, not an `if` around them. Matches.
- `RemoveAndAdd` (was +32): the inlined `SetSectorPtr` (call line 384) comes before `SetListPtr` (385). Matches.
- Constructor (same size, store scheduling): the line table gives `m_fDamageImpulseMagnitude` as the first damage
  field (the memset's location is its first store's) and `bDontProcessCollisionOurSelves` as the last flag write
  (194, after `m_pNOCollisionVehicle`); both applied, but it only matches with the quaternion zeroed before
  `m_fPrevDistFromCam`, which the line table contradicts (196). Marked FAKEMATCH, cleanup issue #932.

**Learned:** columns again settled most of it: one `&&` per line on an else-if chain, a local reused for two
quantities (no second local in the DWARF), early-return range checks. New symptom files:
`range-check-as-early-return-not-wrapping-if.md`, `else-if-and-conditions-from-columns.md`; RemoveAndAdd added to
`inlined-call-line-orders-a-setter-among-flag-stores.md`.

**Not solved:** `ApplyCollision(CEntity*)` (argument scheduling around the two `ReportCollision` calls, opposite in
each branch; nesting the vehicle test as the line table does changed nothing), both `AttachEntityToEntity`
overloads (the original keeps pEnt's `bInfiniteMass` test in its own branch with an `ldrb`; ours folds it with
`!bHangingPhysics` into an `and i1` that Reassociate orders hanging-first; splitting it by IR surgery fixes the order
but not the load width) and `CanPhysicalBeDamaged` (the original materialises the `1` twice where it stores true and
returns true). Details in the draft's first comment.

**Next:** those four, then the undrafted functions (ApplySpeed, ApplyFriction, ApplySoftCollision,
PositionAttachedEntity, the collision processing).
