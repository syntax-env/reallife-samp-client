# 2026-10-31: TaskPlayer's swim functions match; PlayerPed source shapes

**Done:** chunks #177 and #160 (deep dive).

- `wip/Code/Task/TaskPlayer.cpp`: 30 of 37 to 36 of 39 compiled functions (the two new ones are the out-of-line
  `CreateFxSystem`/`DestroyFxSystem`, which the original has as strong symbols). Matching now:
  - `CTaskSimpleSwim::CTaskSimpleSwim` (C1/C2): `m_nSwimState = SWIM_IDLE;` in the body, not the init list
    (`docs/symptoms/constructor-member-in-the-body-moves-the-merged-store.md`).
  - `ProcessSwimAnims`: the cases in the line table's order (JUMP, DIVE, UNDERWATER, BREAST, CRAWL, IDLE),
    `if (m_nSwimAnim != X)` for DIVE/BREAST/CRAWL, `if (!m_bAddedIdleAnim) {...} else if (...)` first; and a
    **logic fix**: the dive angle reset is `80.0f * PI / 180.0f` (1.3962634), not `1.396f`.
  - `ProcessSwimmingResistance`: JUMP before DIVE (the line table's order), and a **constant fix**: the surface
    height ramp multiplies by `SWIM_IDLE_HEIGHT_BELOW_WATER - SWIM_CRAWL_HEIGHT_BELOW_WATER` (0.55f - 0.2f =
    0.35000002), not `0.35f`. The DWARF's `TweakFloat` consts (lines 2603-2614, 1909-1930) give the names; the
    locals `fFootPos`/`fReqZSpeed` are the DWARF's.
  - `CreateFxSystem`/`DestroyFxSystem` defined without `inline` (the original's are `T`): the out-of-line
    `CreateFxSystem` lands at the end of the object as in the original, and `ProcessEffects` drops to 1440 bytes
    (1436), "water_ripples" back in `.rodata.str1.1`.
  - `ProcessControlInput` 2720 to 2716 bytes: the speed test first in each `||` of the stick branch hoists the
    `m_fDiveSurfaceSpeed` load (`docs/symptoms/load-hoisted-above-a-test-from-the-or-operand-order.md`).
- `wip/Code/Peds/PlayerPed.cpp`: no count change (100 of 106); source shapes from the DWARF with no byte change:
  `ProcessControl`'s lock-on type test as the original's `GetIsTypePed()` if/else-if chain (line 774), and
  `HandleTapToTarget`'s to-player vectors per component.

**Learned:**

- Case and arm order from the line table matters even when the layout agrees: it decided an if-converted call
  and a spill (`docs/symptoms/switch-case-and-branch-order-from-the-line-table.md`).
- `ProcessControlInput`'s dive-angle clamp (line 2054): the original compares `MIN(x, hi)` with the lower bound
  (one MIN value used twice). Every macro order, ternary and `CMaths` form compares `x`; there are no non-const
  statics for the bounds in the DWARF. Still open.
- `ProcessEffects`: the original's DIVE block keeps the merged `AddAudioEvent` tail and the last foot block branches
  into it; the line-table order (DIVE after BREAST/CRAWL) in three shapes didn't flip it.

**Next:** the 2054 clamp (find a form that keeps the MIN as one value with two uses before InstCombine);
`ProcessEffects`' tail merge; `ProcessPlayerWeapon` from `nAttackCombo`'s location list (const 0, 0xc, 0xb, 2 in
code order); PlayerPed as in its first comment.
