# 2026-10-30: TaskJumpFall.cpp, another pass (#175)

## Done

- `wip/Code/Task/TaskJumpFall.cpp`: 185 to 194 of 206 functions matching. Matched CTaskSimpleFall::ProcessPed,
  CTaskSimpleClimb::TestForVault, TestForStandUp and StartAnim, CTaskSimpleLand::ProcessPed, CTaskSimpleJetPack's
  constructors (and Clone, which inlines them) and CTaskComplexFallToDeath::CreateFirstSubTask.
- Logic fixes found on the way: CTaskSimpleLand::ProcessPed only clears `m_pAnim` when it played the move anims (the
  draft cleared it also when `m_bDontPlayAnim` was set); CTaskComplexFallToDeath::CreateFirstSubTask tests the
  knocked-back animation after the switch, not only in its default (same behaviour, since the cases store values
  that fail the test, but the original's shape).
- CTaskComplexInAirAndLand::ControlSubTask's `m_bDisableClimb` test moved into the inner `if` (line table), which
  doesn't match yet.

## Learned

- The evidence that decided most of these: locals' decl lines (TestForStandUp/TestForVault declare `fTemp`,
  `vecTemp`, `nTemp`, then `CVector vecTargetPos = vecHoldPos;`; FallToDeath declares
  `CVector linear_force = m_NudgeVec;` and a block-local `pKnockedBackAnim` for the blend's result), inlined call
  lines (ProcessPed's `m_ik.SetFlag(8)` is on the line before `bFallenDown = true`) and the constructor's line table
  (which members are in the init list).
- `!a && !b` and `a || b` with swapped returns aren't the same to clang: TestForVault matched only as
  `if (!vehicle && !ScanToGrab(...)) return true; return false;`.
- Three new symptom files: a flag pair stored as one halfword per case, a default-case test that blocks a switch
  lookup table, and constructor fields zeroed in the body.

## Next

- The twelve left are listed in the draft's first comment; the largest (Climb::ProcessPed, ScanToGrabSectorList,
  JetPack::ProcessControlInput, CalcFall) are still first drafts.
