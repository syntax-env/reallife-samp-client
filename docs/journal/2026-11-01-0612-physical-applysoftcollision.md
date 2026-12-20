# 2026-11-01: Physical.cpp: ApplySoftCollision(CEntity*) drafted and matching (chunk #128)

**Done:** `wip/Code/Core/Physical.cpp` from 52/55 to 53/56: `ApplySoftCollision(CEntity *, CColPoint &, float &)`
(940 bytes) drafted from the binary and the DWARF, matching.

- Shape: a ped-physics entity calls `ApplyCollision` first and ignores its result (the original goes on into the
  soft collision); a monster truck (`GetVehicleType() == 1`, the model-info enum) bends the normal along its up
  vector or uses `SOFTCOL_SPEED_MULT2`; `bHangingPhysics` zeroes the centre of mass; a car's piece types 13 to 16
  (the "car line") get their own impulse and lose 90% of the normal along the right vector.
- The depth clamp is `MIN(SOFTCOL_DEPTH_MIN, colPoint.GetDepth())`: `CMaths::Min` gives the same bytes but an
  inlined call the original lacks (`tools/dwcmp.py`'s `calls-extra`). The car-line product is
  `colPoint.GetDepth() * SOFTCOL_DEPTH_MULT * ...` (operand order of the first `vmul`); the general one
  `SOFTCOL_DEPTH_MULT * MIN(...) * ...`.
- The tail is `if (fImpulseMagnitude != 0.0f) { vecForce...; ApplyForce(...); if (< 0) negate; return true; }
  return false;`: the DWARF's vecForce block spans the negation, and written as an early `return false` the shared
  false block is laid out after the test instead of at the end.

**Looked at, not changed:** `ApplyCollision(CEntity*)`'s two ReportCollision calls have the same rows and columns as
ours (1901:16/152 and 1949:16/152); only the pre-RA schedule differs, so the source of the calls isn't the cause.
`AttachEntityToEntity`: no inlined getter for the hanging test in the DWARF, even one without code.

**Next:** `ApplyFriction(float, CColPoint &)` (1148 bytes; the DWARF gives the spark block's TWEAK_ constants and
locals), then the other undrafted functions.
