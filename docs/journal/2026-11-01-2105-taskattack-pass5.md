# 2026-11-01: TaskAttack pass 5, size gaps from the DWARF (chunk #165)

**Done:** `wip/Code/Task/TaskAttack.cpp` goes from 383/398 to 389/398 matching functions (72,984 to 78,108 bytes).
`CTaskComplexKillPedOnFootArmed::CreateSubTask` (was 64 bytes long) and `CTaskSimpleUseGun::SetMoveAnim` (12 short)
match; with their sizes right, the four functions that only differed by an in-unit tail call's offset (`ClearAnim`,
`KillPedOnFoot::CreateNextSubTask`, `DestroyCarMelee::CreateFirstSubTask`, `KillPedOnFootArmed::ControlSubTask`)
match too. `CTaskSimpleGangDriveBy::ProcessPed` has its size (was 4 short). The unit stays in `wip/`: four functions
are still a few bytes off.

**Learned:**

- KillPedOnFootArmed::CreateSubTask: the DWARF's `vTargetPos` is a `CVector` with no location at the seek case's
  outer block (line 7592, whose only code is `add r4, this, #0xc`): a dead copy declared before the `if` chain, with
  `float fRadius;` on the line before. Declaring it there moved `this` from `sb` to `r6` and took 64 bytes of `.w`
  encodings off (`dead-outer-scope-local-copy-keeps-its-address-register.md`). The cop's `Say(43/199)` is two calls in
  an `if`/`else` (lines 7636 and 7643, merged by sinking), not a `?:` argument
  (`two-calls-sunk-into-one-give-a-two-armed-ite.md`).
- SetMoveAnim: the ducking and stopped paths end `m_bMoveControl = false; return;` (the shared `strb` has line 0:
  `merged-store-at-line-0-means-early-returns.md`); the stance clamp is `1.0f - MAX(0.0f, MIN(1.0f, ...))` on one line
  (line 3140, one column); the four setter blocks are `SetBlendAmount`, `SetBlendDelta`, `SetSpeed`, `SetFlag`, with
  `SetBlendAmount(-fBlendX)` (the DWARF's inlined-call lines: `sunk-call-sequence-order-from-inlined-call-lines.md`).
- GangDriveBy::ProcessPed, a logic fix: the weapon test is `if (pWeaponInfo && GetWeaponFireType() !=
  FIRETYPE_INSTANT_HIT) return true;` (a NULL weapon info carries on; the draft returned), and the `AddWeaponModel`
  test is inside `if (m_nRequiredAnimGroup == ANIM_STD_PED)` (line 7977 at depth 2). What's left is an exact tie in
  MachineBlockPlacement's CFG-conflict test for the AimGun block (0.1 against 0.1 with 50% branches).
- GetAvailableComboSet: early return for the command test, `pWeaponInfo`/`nComboSet` at function scope (DWARF),
  `int8 nComboSet = pWeaponInfo->GetMeleeCombo();` and line 824 `nNextCommand != MCOMMAND_ATTACK_2 && nComboSet ==
  MCOMBO_UNARMED_1 && (...)` (its columns 38/71 fit exactly); no byte change, the original jump-threads one edge
  ours if-converts.
- FightStrike: `fBoundCentreDist`/`fSphereDist` start at 0, the bound-centre distance goes in `fBoundCentreDist`, and
  `nColPieceType = 3` is passed to `FightHitPed`: all three location lists now equal the original's (`dwcmp
  --loclists`); the size gap (an extra `&vec` register, no `ldm`) is unchanged.
- BeHitWhileBlocking: the original's switch is a `tbb` over 7..12 with a separate KNIFE entry jump-threaded past the
  `m_nComboSet` tests. A fall-through `case MCOMBO_KNIFE:` gives the table but not the threading: LVI threads only on
  the switch's own value, and `switch (int8)` is on the `sext` while the test is on the `i8`.
- SeekCover::CreateFirstSubTask: MachineCSE reuses the NULL return's `mov 0` (in the second test's block) for the
  constructor's zero stores, so PHIElimination splits the return edges; the original keeps them apart. Cause not
  found.

**Next:** FightStrike (+8), BeHitWhileBlocking (-12), GetAvailableComboSet (+4), SeekCover (+16), then the
same-size five and the globals (see the draft's first comment), then the move to `src/`.
