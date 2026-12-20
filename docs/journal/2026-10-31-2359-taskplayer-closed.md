# 2026-10-31: TaskPlayer.cpp builds from src/ (chunk #177 closed)

**Done:** chunk #177 (stacked on #989 and #983). `CTaskSimplePlayerOnFoot::ProcessPlayerWeapon` went from 5360
bytes, idiff 0.933, to the original's 5364 bytes, idiff 0.980, with the code of every block matching; only block
placement differs. It's in `config/nonmatching.csv`, and `Code/Task/TaskPlayer.cpp` moved from `wip/` to `src/`
(`make` identical, with the function taken from the original). Three source changes, each from the binary:

- Line 634 is a negated test with its arms swapped: `if (!pTargetVehicle && !pTargetPed && WeaponType !=
  COUNTRYRIFLE && WeaponType != FLAMETHROWER) { nTargeting ... } else { AimWeaponLeftRight ... }`. The line table
  puts the `nTargeting` arm (638-646) before the aiming arm (658-702), which settles it; every `||` form tried before
  put the folded weapon compare first (`docs/symptoms/else-block-lines-before-the-then-block-mean-an-inverted-test.md`).
- Line 632 is `pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM) && !...->m_bFreeAiming`, the flag test second: the
  two tests merge into one `and`, GVN's PRE moves the bitfield load up (no debug location: the original's `ldrh` has
  no line-table row), jump threading no longer threads the line-712 `else if`, which retests both flags from the
  same registers as the original does (`docs/symptoms/flag-test-order-swapped-by-the-merged-and.md`).
- Line 626 is `(IsLockOnMode() || GetInputType() == JOYPAD) && !pTargetPed && !pTargetVehicle`: IR surgery showed
  the original's `or(or(pTV, pTP), JOY)`; with the vehicle test first, Reassociate's `canonicalizeOperands` (lower
  rank on the left: `pTargetPed`'s icmp is shared from an earlier line) gave `or(pTP, or(pTV, JOY))` and the pair in
  the other order. The columns fit a middle operand of 12 characters (`!pTargetPed` is 11, `!pTargetVehicle` 15).

**Learned:**

- Debug locations explain where an instruction came from: no row (the instruction inherits the previous one) means a
  pass made it without a location, such as GVN's PRE or a hoist that merged two different lines; `0:N` is a
  location-less instruction at a block's start (the column is the previous row's), such as the second half of a
  condition instruction selection split.
- Block placement: `-debug-only=block-placement` prints, for each chain end, the ready blocks with their frequencies;
  the next block is the first with the highest frequency. The remaining difference is two such picks: the else-else
  after line 712 (0.001979) beats the 522-536 blocks (0.001909) the original places there, and line 626's
  `IsLockOnMode()`-false path (0.001218) beats the 533 use-gun block. The spelling of the 712 test (`== true`,
  `!(... == ...)`) doesn't change them: InstCombine canonicalises it.

**Next:** the block frequencies above (a branch weight somewhere upstream of lines 600 and 522, for instance the
long targeting condition before line 610, or `goto LOOK_AT`'s structure); then the function can leave
`config/nonmatching.csv`. The stealth kill's `nAttackCombo` value and the look-at grouping (line 854) stay
unconfirmed.
