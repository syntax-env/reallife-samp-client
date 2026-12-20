# 2026-11-01: TaskAttack pass 7: no size gap left (chunk #165)

**Done:** `wip/Code/Task/TaskAttack.cpp` goes from 392/398 to 394/398 matching functions (80,612 to 81,548 bytes).
`SeekCoverUntilTargetDead::CreateFirstSubTask` (16 bytes long) and `FightHitObj` (same size) match; every function
now has the original's size. Four differ (`CTaskSimpleFight::ProcessPed`, `ChooseAttackAI`,
`GangDriveBy::ProcessPed`, `BeHitWhileMoving::StartAnim`), so the unit stays in `wip/` (at most two may go to
`config/nonmatching.csv`).

**Learned:**

- SeekCover: line 10518's columns put the `m_pCoverPed` load at the condition's start and the target test at the
  `&&`: the source is `if (m_pCoverPed && m_pTargetPed)`. SimplifyCFG speculates the target test (a call result in a
  register) into the first block as `or i1 %target_null, %cover_null`, and SelectionDAGBuilder splits it with the
  target first; one NULL feeds both edges, so MachineCSE no longer hands the constructor's zero stores the second
  test's NULL. New symptom `and-terms-merged-and-split-test-the-second-term-first.md`.
- FightHitObj: the original's `ObjectDamage` call has no line (a line-0 row): three copies, one per branch of
  `>= 200` / `else if` / `else`, tail-merged by BranchFolding. That keeps the chainsaw test's `GetWeapon()` in its own
  block, so `pPed + 0x5a4` isn't shared. The chainsaw test sits in currentCombo's lexical block (depth 2). New symptom
  `call-without-a-line-is-tail-merged-copies.md`.
- ChooseAttackAI, by IR surgery: the original's line 1661 is one block, `or i1 %fcmp, %tobool` with the flags' zext
  above it in the rand() block; swapping the `or`'s operands of a variant's IR gives the original's bytes. Ours keeps
  the tests apart (the zext is shared with the `& 0x40` test: two bonus instructions for FoldBranchToCommonDest); a
  variant with a dominating zext merges them before Reassociate, which ranks the `& 2` test lower and puts it first.
  The source that merges them fcmp-first isn't found.
- StartAnim: the DWARF has no `bFall` (only nAnim and iCurrentAnimId) (**corrected** in 2026-11-02-0039: it lists
  `bFall` at line 4395, a constant in the high-impact block, and line 4431 tests it), so line 4431 tests nAnim
  (`< ANIM_STD_HIT_FRONT` gives the same code as the flag did). The original's case 2 branches on its `rand() & 1`
  test (the select's condition); ours compares nAnim with 31.
- DWARF-led, no byte change: GangDriveBy reads `m_nHealth` (no inlined GetHealth), has no `nGroup` local and starts
  `nDoor` at 0; ProcessPed's SHUFFLE_SIDE_END_TIME is `static const` (no location, as in the original).

**Next:** two of ChooseAttackAI (the fcmp-first merge), StartAnim (case 2's select threading), GangDriveBy (AimGun
placement tie) and ProcessPed (m_nComboSet's register) must match, then the declared-only globals and the move to
`src/`.
