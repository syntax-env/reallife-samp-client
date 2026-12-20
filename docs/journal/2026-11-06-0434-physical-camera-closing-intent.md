# 2026-11-06: Physical.cpp's closing intent pass, Camera.cpp's tweaks and enums

## Done

- `Physical.cpp` (#1596): every function read; `tools/dwcmp.py -a --types --inlined` differences fixed where the
  bytes allow (inlined helpers the original uses or lacks, the `pPed` local it lacks, statement order, function-scope
  tweaks as non-const statics), comments on non-obvious logic and an original slip. What's left is explained in the
  PR (location-list hints, `CVector` constructors in inlined operator copies, two libc++ `<type_traits>` constants).
- `Camera.cpp` (#1590, part): the 19 file-scope tweaks the compile unit lists now name their literals; the DWARF's
  `AIMWEAPON_*`, `FOLLOW_PED_*`, `FOLLOW_CAR_*`, `CIdleCam::ZOOMING_*`, `eArrestCam` and `FADING_*` enums are declared
  and used. No line-by-line read of its 14,000 lines yet.

## Learned

- An unused file-scope `static TweakFloat` leaves no DWARF in ours; cuenums lists it as "only in the original" until
  the literal it stands for uses it.
- Bitfield setters merged into one load/`bic`/`str`: the inlined-subroutine ranges say which setter came first (it
  owns the load) and which last (it owns the `bic`/`str`). `SkipPhysics`' and `ProcessControl`'s `SetHasContacted`
  ... `SetHasHitWall`, with the two raw flags between, came out of `dwcmp`'s "call missing" moving from one to the
  other as the order changed.
- A `vabs` with no inlined `CMaths::Abs` in the DWARF is the `ABS()` macro (or a builtin), not the inline.
- `if (A) {} else if (B) {...}` in `ProcessCollisionSectorList_SimpleCar` can't become `if (A) continue;`: the block
  layout changes on both builds.

## Next

- `Camera.cpp`: the 13 enums still only in the original (`FRUSTUM_*`, `SCRIPT_ZOOM_*` (case labels only so far),
  `PED_MAX_ZOOM_*`, `CAR_NULL...`, `BIG_MESSAGE_*`, `eMouseButtons`, `eGunCommand`, `eDrivebyStyle`,
  `MAX_NUM_ENTITIES`, `VehHandlingFlags`, `WO_*`, `TARGET_*`), its dwcmp differences and the full read.
- `Pad.cpp` (#1595): what its last `Released.` comment lists.
