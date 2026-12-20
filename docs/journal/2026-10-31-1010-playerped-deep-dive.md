# 2026-10-31: PlayerPed deep dive (chunk #160)

**Done:** `wip/Code/Peds/PlayerPed.cpp` goes from 98 to 100 of 106 functions (checked with the default Windows
clang). Part of #160; the unit stays in `wip/`.

- `CPlayerPed::FindWeaponLockOnTarget` matches: the original inlines no `CVector` `operator-` there (no DIE, the
  `vsub`s on the function's own line), so the distance is written per component,
  `CVector2D vec2DPedDistance(target->GetPosition().x - GetPosition().x, ...)`. That gives the original's
  `cmp r4, #0; bne` instead of `cbnz` (`docs/symptoms/vector-difference-without-an-inlined-operator.md`).
- `CPlayerPed::ProcessAnimGroups` matches (908 to 944 bytes): the DWARF's location lists start
  `bRemoveStdMeleeCombo`/`bRemoveExtraMeleeCombo` at `constu 0` and `nAnimGrp` at `constu 0`, so the flags start
  `false` and are set `true` (`!= ANIM_STD_PED` tests, `if (nAnimGrp != referenced) {`, an `else` setting both for
  the non-melee path), `nAnimGrp = ANIM_STD_PED`
  (`docs/symptoms/bool-flag-default-from-its-first-const-location.md`). Logic unchanged.
- `ProcessControl`'s random speech delay is `GetRandomNumberInRange(3000, 4500)` (the inlined copy's `min`/`max`
  are `const 3000`/`const 4500`), not `GetRandomNumberInRange(0, 1500) + 3000`. Same value; no byte change.
- `SetRealMoveAnim` lost its `grp` local (the DWARF has none); no byte change.

**Learned:**

- `ProcessControl`'s last difference (the `ClearLookFlag` block at line 962) is a block-placement tie, not a
  condition shape: with `!prof` 51:49 on the PED_ATTACK branch in our IR the whole function matches. The candidate
  edge is 124 and the two other predecessors' edges 31 each (block frequencies scaled so the rarest block is 8), and
  `hasBetterLayoutPredecessor` rejects at `>=`. The original's integer frequencies round differently, so some other
  branch of the function has other weights
  (`docs/symptoms/block-placement-tie-from-integer-frequencies.md`). The columns say the region from line 891 to 1023
  is one tab deeper than the draft and that 917/944 are `if (pPad && ...)` (tried: no change).
- `HandleTapToTarget`'s gap is register pressure in the ped loop (the original keeps 0.66 in a register and
  rematerialises 1.0; ours hoists 1.0 and spills `-this`). Nesting the loop's tests as blocks, as the DWARF's lexical
  blocks show, changed nothing.
- `-mllvm -view-machine-block-freq-propagation-dags=integer -mllvm -view-bfi-func-name=F` writes the machine block
  frequencies as `.dot` files (into `TMPDIR`), the only frequency dump this clang has (`-print-machine-bfi` doesn't
  exist in LLVM 5).

**Next:**

- `ProcessControl`: find the branch whose weights differ (start with the enclosing block of 891-1023 and the
  move-state switch, whose lines give default/RUN/NONE order); compare `.dot` frequencies of variants against the
  needed rounding (block A not a multiple of 8 of the rarest block).
- `ProcessWeaponSwitch`, `SetRealMoveAnim`, `HandleTapToTarget` as listed in the draft's first comment;
  `ForceGroupToAlwaysFollow` and `SetPlayerMoveBlendRatio` follow once the sizes match.
