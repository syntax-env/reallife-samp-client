# 2026-11-02: TaskAttack pass 8: StartAnim matches (chunk #165)

**Done:** `wip/Code/Task/TaskAttack.cpp` goes from 394/398 to 395/398 matching functions (81,548 to 82,224 bytes).
`CTaskSimpleBeHitWhileMoving::StartAnim` matches. Three differ (`CTaskSimpleFight::ProcessPed`, `ChooseAttackAI`,
`GangDriveBy::ProcessPed`), so the unit stays in `wip/`: one more must match before the move.

**Learned:**

- StartAnim: the DWARF does list `bFall` (line 4395, `DW_AT_const_value 1`, in the high-impact block): pass 7's note
  that it doesn't was wrong. The fall test is `if (bFall)`, with `bFall = false` beside each non-falling choice (case
  2's `HIT_BACK`, the default's `HIT_WALK` and `HIT_FRONT`), case 2 written as an if/else on `rand() & 1`. The flag's
  select shares the `and x, 1` with the value's, so the value stays `shl (and x, 1), 3` and the case branches on its
  own bit test; the switch compare order (1, 3, 2) follows. New symptom
  `bool-flag-set-beside-a-choice-threads-a-case-on-its-own-bit-test.md`. Logic slip fixed with it: the unused
  `GetRandomNumberInRange` in the "no anim" branch is `(1000, 3000)` (the inlined call's constant parameters), not
  `(0, 1000)`.
- GangDriveBy: the switch on `m_nLastCommand` starts with case 0 (case 1's test is line 8105, seven lines after the
  switch at 8098: `{`, `case 0:` and its three lines). Same bytes. With cases 0, 1, 6-7 and default only the table
  still has 8 entries, but case 0 first then needs the cases 2-5 copy (FAKEMATCH #728 stays). The AimGun tie in
  integers (`-debug-only=block-freq,block-placement`): the rarest block (case 1's `m_nAttackTimer = 2 * ...`,
  6.212e-5) scales to 8; the conflicting edges are 557 and 139, `* 0.2` and `* 0.8` both 111. The original's layout
  needs the flag-test block (278.6 now) in [277.5, 278) or [282.5, 284), i.e. a rarest block 0.2-0.4% more or
  1.4-1.9% less frequent. 22 `&&`/`||` term swaps and 6 switch shapes keep the tie (or change the size).
- ChooseAttackAI: Reassociate canonicalises every `and i1`/`or i1` by rank (lower first), and the `& 2` test's rank
  chain starts at the flags phi, above `rand()` in the same block, so any merge before Reassociate tests `& 2` first.
  The original's fcmp-first merge must come from a SimplifyCFG after Reassociate; what blocks FoldBranchToCommonDest
  until then isn't found (seven condition/return shapes change nothing).

**Next:** one of ChooseAttackAI, GangDriveBy::ProcessPed and CTaskSimpleFight::ProcessPed must match; then the
declared-only globals and the move to `src/` with the other two in `config/nonmatching.csv`.
