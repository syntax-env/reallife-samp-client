# 2026-11-01: PedIntelligence.cpp, seventh pass (chunk #159)

**Done**

- `wip/Code/Peds/PedIntelligence.cpp` stays at 200 of 204 (clang.exe); source shapes the DWARF and line table
  support, without changing bytes:
  - `TestPedStuck`: the frame test is `if (!((3 + pPed->RandomSeed + CTimer::m_FrameCounter) & 7)) {...} else
    m_nStuck = 1;` (line 117's columns 8, 12, 14, 31, 33 fit only this order and the `!(`); the landing branch
    stores `m_nStuck = 0;` before `m_nStuckCounter = 0;` (the merged 32-bit store carries the counter's line, 138,
    two lines after the inlined SetIsStanding at 136); `nPlaceOnGround` is declared in the else-if body, not an inner
    block (the else-if body's statements are at three tabs, `m_nStuck = 2` too).
  - `ScanForCollisionEvents`: the MAX macro at 3301 and direct `m_pDamageEntity` / `m_fDamageImpulseMagnitude`
    reads where the DWARF has no inlined getter (dwcmp's `calls-extra`).
  - `GetMoveStateFromGoToTask`: the DWARF's locals (`pSimplestTask`, `taskGoTo` in a block).

**Learned**

- `TestPedStuck`'s last 4 bytes are block order: moving the `m_nStuck = 2` block after the `m_nStuck == 0` test's
  block in the optimised IR matches the function byte for byte. Branch folding keeps the merged `strh` tail in the
  successor's layout predecessor, which then falls through and isn't tail-duplicated
  (`docs/symptoms/merged-tail-goes-to-the-fall-through-block.md`). Clues left: the original's `movs r0, #1` and the
  test's `ldrh` have no location (line 0) where ours have lines, so something merged or created them; GVN load PRE,
  JumpThreading's partially-redundant-load path (bails here: the GEP is in the load's block) and SimplifyCFG's store
  sinking (the `m_nStuck = 0` store would sink with `m_nStuck = 1` and lose the 32-bit store merge) don't fit.
- `ScanForCollisionEvents` matches byte for byte with `-mllvm -simplifycfg-sink-common=false`: the fHitSpeed sink is
  its only difference (`docs/symptoms/sink-common-off-confirms-a-sink.md`). The sink takes the fadd (3 phi'd
  values), the fmul and the speed.z load; the original's -1 path ends in `vsub` (InstCombine's negation) but that
  only happens after the sink.
- Tried for TestPedStuck without effect: `nPlaceOnGround != -1`, `if (!m_nStuck)`, no outer `{ CColPoint ... }`
  scope (contradicts the DWARF anyway).

**Next**

- What stops the fHitSpeed sink in the original (the eight lines between 3345 and 3353; a second conditional
  predecessor of the join or a different last instruction in one arm would), and what puts the `m_nStuck = 2` block
  after the test (the line-0 `movs r0, #1` and `ldrh` point at a pass creating or merging them). Then
  ScanForEventsNow's tail call, the data order and the move to `src/`.
