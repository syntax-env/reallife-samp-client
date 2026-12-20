# 2026-11-02: TaskAttack moves to src/ (chunk #165)

**Done:** `src/Code/Task/TaskAttack.cpp` builds from `src/` and `make` is identical. `ChooseAttackAI` matches, so
398 of the unit's 400 functions match; `CTaskSimpleFight::ProcessPed` and `CTaskSimpleGangDriveBy::ProcessPed` (same
size, register rotation and a block-placement tie) are taken from the original through `config/nonmatching.csv`.
The move needed the declared-only globals defined, an inline `CTaskSimpleChoking::Serialize`, an out-of-line
`CTaskComplexKillAllThreats::GetNextThreatPed` and `ProcessPed`'s if/else arms in the original's order.

**Learned:**

- ChooseAttackAI: the inner test's body repeats the final `fRandAttack > 0.5f && (nCurrentComboFlags & 1)` test
  (the original's lines 1669-1677 have no rows, and the final test's code is at line 0: two copies sunk into one).
  The copy uses the flags' zext on both sides of line 1661, so GVN's PRE moves it into the rand() block and only the
  late SimplifyCFG, after Reassociate, merges the `& 2` test: fRandAttack's test stays first, as in the original.
  New symptom `repeated-tail-test-keeps-a-zext-for-a-late-merge.md`.
- Globals: the compile unit's variable DIEs give the order (the subprogram DIEs among them are the scopes of
  function statics, not definition points). `FIGHT_CONTROL_BLOCK_MINTIME`/`MAXTIME` are `int` in the DWARF (the
  draft declared `uint32`); `m_aComboData`, `m_aHitOffset` and `m_sStrikeSpheres` weren't defined at all.
- The emitted set: the original has `CTaskSimpleChoking::Serialize` as a weak (in-class) function, saving the
  attacker as `if (m_pAttacker) { ref = GettPoolPedRef(...); save } else { ref = -1; save }` (a ternary gives 40
  bytes less), and `GetNextThreatPed` as a global function (the draft's `inline` dropped it; its callers still
  inline it).
- Function order: `FightStrike` came out before `StartAnim`, `ChooseAttackPlayer` and `ChooseAttackAI`. The
  original's `ProcessPed` calls them from lines 340-345 and `FightStrike` from 439: the `m_pAnim == NULL` arm comes
  first (`!m_pAnim` would give the load its own column; the original has one row at the condition's column). It
  doesn't change `ProcessPed`'s allocation. New symptom `callee-order-shows-the-if-else-arm-order.md`.

**Next:** the two functions in `config/nonmatching.csv` (`CTaskSimpleFight::ProcessPed`'s register rotation,
GangDriveBy's AimGun tie); the cleanups #1072 and #1122.
