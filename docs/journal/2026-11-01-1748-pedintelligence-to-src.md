# 2026-11-01: PedIntelligence.cpp builds from src/ (chunk #159)

**Done**

- `PedIntelligence.cpp` moved from `wip/` to `src/`; `make` is identical. 200 → 203 of 204 functions (the 204th,
  `CDecisionMaker`'s constructor, is a weak copy whose kept copy is another unit's).
  - `CPedStuckChecker::TestPedStuck` (1968 → 1972 bytes, matches): the location lists (`tools/dwcmp.py --loclists`)
    gave `int32 nSolution = 0;`, `float fZ2 = 0.0f, fZ1 = 0.0f;` and, in the frame block, `fZ1 = 1.0f;` (a const 1.0
    entry from the block's first instruction) with `vecCheckDelta.z += fZ1; fZ2 = pPed->GetPosition().z - fZ1;`
    (fZ2 in s0 across ProcessVerticalLine; line 122's columns 31/33 are `.z` and `-`). These change no code. The
    last 4 bytes come from a FAKEMATCH: `else goto stuck1;` with `m_nStuck = 1` at the end of the scope (cleanup
    #1127), which puts that block after the `m_nStuck = 2` one as the IR surgery of pass 7 did.
  - `CCollisionEventScanner::ScanForCollisionEvents` (2868 → 2888 bytes, matches): a `__builtin_assume` after the
    third arm's assignment stops the z-term sink (FAKEMATCH, cleanup #1126).
  - `CEventScanner::ScanForEventsNow` matches with the sizes fixed (its tail call).
  - The statics are defined where the compile unit's variable DIEs put them
    (`docs/symptoms/global-definition-order-from-the-cu-variable-dies.md`); the missing `CDecisionMakerTypes`
    arrays, `m_pPedDecisionTypes` and `m_sDeadPedWalkingTimer` are defined.

**Learned**

- The CU's top-level variable DIEs list the definitions in source order, constants folded away included
  (`g_HalfPedHeight` at line 1158 has no address). With the creation-order layout rule this placed every global.
- In the original `TestPedStuck`, `movs r0, #1` and the test's `ldrh` are line 0: `getMergedLocation` (r300080)
  returns no location only when line or column differ, so branch folding merged them with copies from other lines,
  or a pass created them (GVN load PRE gives inserted loads no location when the load's block doesn't dominate the
  predecessor). `nPlaceOnGround`'s list keeps `=2` at the `== 2` arm's test block (SpeculativelyExecuteBB moved the
  dbg.value there); ours keeps only the initial 0, so the original simplified those arms in another order.
- `ScanForCollisionEvents`' sink only has to be stopped at the first SimplifyCFG after inlining: the next InstCombine
  turns the `-1.0f *` arm's last `fadd` into `fsub`. Redundant `else if (theta2 <= 0.0f)`/`< 0.0f` tests aren't
  folded (2884 bytes), `(float)(double)` round trips fold before inlining.
- Location-list hints left in this function: `vol` has a `=40.0` entry in the original (ours `=0` then d8) and
  `pDamageObj` is in r10 (ours has no location); neither changes code.

**Next**

- The two FAKEMATCHes (#1126, #1127).
