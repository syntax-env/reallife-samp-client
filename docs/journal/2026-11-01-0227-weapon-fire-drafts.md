# 2026-11-01: Weapon.cpp's last four functions drafted (#196)

**Done**
- `wip/Code/Weapons/Weapon.cpp` (#196): `Fire`, `FireInstantHit`, `DoBulletImpact` and `FireInstantHitFromCar` are
  drafted from the binary, so all 47 of the unit's functions are in the draft (41 match, as before). Where they
  stand:
  - `FireInstantHitFromCar`: same size, ratio 0.95. Only the non-bike block's `+=` differs (load order of origin.y and
    .z against .x; the bike block, written the same way, matches).
  - `DoBulletImpact`: 16 bytes short, ratio 0.94 (the object case's force block placement, a head-shot select).
  - `Fire`: 24 bytes short, ratio 0.74. The code lines up; the original keeps `pWeaponInfo` in registers and spills
    `bUseTimer`, ours the other way round.
  - `FireInstantHit`: 28 bytes short, ratio 0.69 (block placement of the camera and IK branches).
- `CHaptics::StartContinuousEffect` is inline in `src/Code/Core/Haptics.h` (the original inlines it at Haptics.h:47).
- `tools/dwcmp.py` found two accessor mismatches in the new drafts: `FireInstantHit`'s
  `GetIsTypePed() || GetIsTypeVehicle()` and `DoBulletImpact`'s `GetType() == ENTITY_TYPE_PED`. Both are fixed, with
  the same bytes.

**Learned**
- `Fire`'s switch: `FireInstantHit` and `FireAreaEffect` always return true, so IPSCCP drops the test of their results.
  `TakePhotograph` and `FireSniper` are called with `this` and other unread arguments left unset (dead argument
  elimination). A stub callee used to iterate on a caller has to read all its parameters, or the caller's argument
  setup changes: `docs/symptoms/stub-callee-drops-argument-setup.md`.
- `GetIsTypePed() || GetIsTypeVehicle()` folds into one `(type & 6) == 2` test, and only the first accessor stays in
  the DWARF: `docs/symptoms/or-of-type-tests-keeps-only-the-first-accessor.md`.
- `DoDriveByShootings` (branch-folding trace, `-debug-only=branchfolding,isel` to get function names): ours merges
  the three `RpAnimBlendClumpGetAssociation` tails ("Using common tail in BB#23 for BB#20, BB#17"). The original's
  bCanShootFwd branch reloads r11 (`[sp, #0xc]`) after its call, which breaks the common tail. So it's register
  allocation's split, not the IR.
- `FireInstantHit`: in the original, the `pTargetPosn == NULL` (Find3rdPersonCamTargetVector) path is followed by
  its own copy of lines 934-938. That's too big for block placement's tail duplication, so the source may repeat
  them (unconfirmed). **Corrected** in `2026-11-01-0327-weapon-pass3.md`: there is no second copy; the
  `!= NULL` block jumps into the shared tail, and only the chain's position differs.

**Next**
- #196: `Fire`'s spill choice (`-debug-only=regalloc`: `bUseTimer` is the post-switch phi, `pWeaponInfo` the
  vreg with defs at the entry and line 269), `FireInstantHit`'s cold blocks, then `DoBulletImpact`'s object case.
  Drafts and notes are in the file's first comment.
