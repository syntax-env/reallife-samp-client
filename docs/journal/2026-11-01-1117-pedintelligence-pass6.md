# 2026-11-01: PedIntelligence.cpp, sixth pass (chunk #159)

**Done**

- `wip/Code/Peds/PedIntelligence.cpp` 198 → 200 of 204 (clang.exe):
  - `CPedAcquaintanceScanner::FindClosestAcquaintance` matches (was 16 bytes short). Three changes, each from the
    line table: the first loop's `i++` is a statement after the load (line 1832, its `adds` right after line 1831's
    load); the acquaintance-type loop tests the flag first (`while (!bIsOtherPedAcquaintance &&
    iAcquaintanceScanType >= 0)`), which keeps the flag's `or`; and the response test is
    `if ((riots && CanJoinLARiot) || HasResponse(...)) bHasEventResponseTask = true;` (line 1893's last branch at the
    `((` column), which moved the outer riot test after the loop.
  - `IsScanPermitted` matches with it (its tail call's offset).
  - `CPedStuckChecker::TestPedStuck` 1976 → 1968 bytes (original 1972, ratio 0.984 → 0.998): the fZ1/fZ2 selects
    match with `cCol1.GetPosition().z` (CColPoint's inline getter; the `.z` column is the same as with
    `m_vecPosition`). Left: one `movs r0, #2; b` the original tail-duplicates into SetOrientation's matrix path.

**Learned**

- Symptoms: `docs/symptoms/flag-first-loop-condition-keeps-the-flag-or.md`,
  `docs/symptoms/getter-call-keeps-a-diamond-select-free.md`, `docs/symptoms/loop-increment-after-the-load.md`,
  `docs/symptoms/if-set-bool-instead-of-or-assignment-moves-a-block.md`.
- GVN (r300080) propagates `x == false` through an `or` on a false edge and an `and` on a true edge, not through
  `xor x, true`: which one the latch gets depends on the operand order of the loop condition.
- TestPedStuck's last difference: the `m_nStuck = 2` block (`movs r0, #2`) falls through into the common
  `m_nStuck` store block before block placement, so the post-RA tail duplicator (which only duplicates blocks that
  end in a branch) leaves it, and MBP never duplicates single-successor blocks. In the original something sat between
  the two blocks in IR order; not found.
- ScanForCollisionEvents: the second fHitSpeed DotProduct is `-1.0f * GetRight()` (the DWARF has `operator*` at line
  3345; unary minus is wrong). `dwcmp` also shows the original's MAX macro at 3301 and direct m_pDamageEntity /
  m_fDamageImpulseMagnitude reads; MAX doesn't change the code.

**Next**

- TestPedStuck's tail duplication (what sits between `m_nStuck = 2` and the store), ScanForCollisionEvents' z-term
  sinking (20 bytes), ScanForEventsNow's tail call; then the data order and the move to `src/`.
