# 2026-11-01: TaskAttack pass 6: three size gaps closed (chunk #165)

**Done:** `wip/Code/Task/TaskAttack.cpp` goes from 389/398 to 392/398 matching functions (78,108 to 80,612 bytes).
`BeHitWhileBlocking` (12 short), `GetAvailableComboSet` (4 long) and `FightStrike` (8 long) match. The unit stays in
`wip/`: `SeekCoverUntilTargetDead::CreateFirstSubTask` is still 16 bytes long and five functions are the original's
size but differ (see the draft's first comment).

**Learned:**

- BeHitWhileBlocking: the "switch" is an `if` chain (`nAttackCombo == MCOMBO_BBALLBAT || ...`), with
  `if (nAttackCombo != MCOMBO_KNIFE && (m_nComboSet == MCOMBO_KNIFE || out of range)) ... else if (nAttackCombo ==
  MCOMBO_KNIFE && (out of range))` inside and `else if (nAttackCombo == MCOMBO_UNARMED_4 && nAttackMove == MATTACK_2)`
  after it: SimplifyCFG builds the switch on the `i8`, so LVI threads the KNIFE edge into line 547's range test (the
  `tbb`'s separate entry). New symptom `switch-from-an-if-chain-lets-lvi-thread-a-case.md`.
- GetAvailableComboSet: line 824's inner test is `nNextCommand == MCOMMAND_BLOCK || nNextCommand == MCOMMAND_IDLE`;
  with IDLE first, the not-IDLE/BLOCK edge isn't jump-threaded past line 827's IDLE test (the mechanism isn't traced).
- FightStrike: the original stores `vecDelta` right before the `FightHitPed` call and keeps it at `sp+0x15c`; ours
  dropped the stores because dead argument elimination saw no use of FightHitPed's `vecDelta` and passed `undef`.
  FightHitPed's DWARF has `CVector vecStrikePos` (line 982) without a location: `CVector vecStrikePos = vecHitPoint +
  vecDelta;` (the sphere's centre; `= vecDelta` alone is the right size but doesn't match) brings the stores back and
  FightStrike matches (`argument-passed-to-a-callee-that-never-reads-it.md`, the other way round).
- SeekCover::CreateFirstSubTask, traced with the debug compiler: MachineCSE's heuristics let the constructor's zero
  reuse the second test's NULL (its block is the constructor block's predecessor, and the NULL's only use is a COPY,
  so the PHI heuristic doesn't apply); PHIElimination then splits the return edges. IR surgery: making the second
  test's phi operand a non-constant gives the original's registers and size except the IT block. No source shape
  found.
- DWARF-led shapes with no byte change: FightHitObj's `fShootForce` is `= -0.5f; if (bPoolBallPhysics) = -0.1f;`
  (its location list now equals the original's); ChooseAttackAI's `nCurrentComboFlags` is a one-line ternary (no
  location, as in the original). FightHitObj's remaining difference: the original doesn't share `pPed + 0x5a4`
  between the two GetWeapon() calls (DAGCombine reassociates the offset into each load only when it has one use).

**Next:** SeekCover (+16), then CTaskSimpleFight::ProcessPed, FightHitObj, ChooseAttackAI, GangDriveBy::ProcessPed,
BeHitWhileMoving::StartAnim (same size), the declared-only globals, then the move to `src/`.
