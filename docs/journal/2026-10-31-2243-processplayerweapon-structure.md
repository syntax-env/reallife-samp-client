# 2026-10-31: ProcessPlayerWeapon rebuilt from the line table (idiff 0.45 to 0.93)

**Done:** chunk #177 (stacked on #983). `wip/Code/Task/TaskPlayer.cpp` stays at 38 of 39 compiled functions; the
last one, `CTaskSimplePlayerOnFoot::ProcessPlayerWeapon`, went from idiff 0.45 (5352 bytes) to 0.93 (5360 against
5364), its first 1331 instructions aligned. The Hex-Rays-shaped draft was rewritten block by block from the line
table and columns (`tools/lines.py --cols`, grouped by line), with logic fixes the binary shows:

- Melee: the stealth kill sits inside `if (nAttackCombo)` as `if (nAttackCombo == X)` (line 380, depth 3; its
  compare left only the sign extension the CTaskSimpleFight constructor's argument shares, `380:8 sxtb`), so the
  location list (const 0, 0xc, 0xb, 2) never shows X: jump threading removed the test and the stealth path's
  DBG_VALUE. The chain is `== 1` / `== 2` / GetBlock / `GetMeleeAttack() && WeaponType == CHAINSAW && ...` (the call
  first: it runs before the compare), then the heavy-weapon check as its own `if (nAttackCombo == 12 && ...)`; the
  no-target branch's IsPressed is a `?:`.
- USE weapons: a `switch` on the weapon type, detonator case first (line 439 is `switch` at depth 3, column 4).
- Projectile case: rocket launchers (35, 36), not flamethrower/minigun (the `||` at column 77 fits
  `WEAPONTYPE_ROCKETLAUNCHER`).
- Camera case: `offset = GetMatrix() * offset;` (no second local in the DWARF; the copy from the temporary shows).
- Reload: `pReloadAnim` at the block's top, `else if (bIsDucking)`, the crouch test through
  `GetCrouchReloadAnim()` (the DWARF's inline at 574), not the two flags.
- ControlGun(7) before PlayerPassiveControlGun (`!GetWeapon() && (walk > 50.0f || ...)`, float literals per the
  columns), the fight-movement `ControlFight(16)`/`(15)` as if/else, the lock-on FindNext branches the other way
  round, `targetOnGround = bFallenDown || state == PED_DEAD` (0x37), the look-at condition as one test, and
  `m_bHaveTargetSelected = (uint32)GetWeaponLockOnTarget()`: the original stores the pointer's lowest bit.
- Lines 237 and 600: the FIRSTPERSON flag first in the source (`docs/symptoms/wide-flag-load-in-an-or-chain-means-flag-first.md`).

**Learned:**

- Column arithmetic works on this file: a qualified static call's column is the qualifier's start (`CHID::`), a
  member call's the method name, a bitfield load's the base expression's start, `!x` the operand's. The original's
  indentation isn't regular (the reload block is at depth 0, some `} else if (` lines), so check a guess against two
  or three columns of the same line.
- `!a && !b` folds into the same `or i1` as an earlier `a || b` and gets shared; `a == NULL && b == NULL` doesn't
  (`docs/symptoms/not-null-and-not-null-shares-an-earlier-or.md`). Line 664's column fits `== NULL`; it costs ratio
  for now (0.960 to 0.933) because the layout after line 634 still differs.

**Next:** (Corrected in `2026-10-31-2359-taskplayer-closed.md`: line 634 is the negated test with the arms
swapped, `!pTargetVehicle && !pTargetPed && WeaponType != ... && != ...`, as the line order of the arms shows.) Line 634 (`pTargetVehicle || pTargetPed || WeaponType == RIFLE || == FLAMETHROWER`): the original keeps
the pointer tests as a two-case `or` tested first, ours merges all four in the first SimplifyCFG (alloca loads are
speculatable) and InstCombine's reassociation puts the folded weapon-type compare first; every operand order and
grouping tried (`|`, parentheses, `!= NULL`) gives ours. `-print-after-all` from the first SimplifyCFG on, against
a guess at what stops the merge in the original. The look-at condition's grouping is unconfirmed (its columns fit
`currTarget && (A) || (B)`, which keeps a NULL-target path the original doesn't have).
