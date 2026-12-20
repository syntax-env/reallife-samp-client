# 2026-11-01: PlayerPed's SetRealMoveAnim matches (a member test written first, a logic fix, an if/else)

**Done:** chunk #160, stacked on #1037. `wip/Code/Peds/PlayerPed.cpp` goes from 101 to 102 of 106.
`SetRealMoveAnim` (2524 to 2640 bytes, matching) took four source changes:

- `if (GetMoveState() == PEDMOVE_SPRINT) { if (pStartWalk) SetMoveState(PEDMOVE_STILL); }` instead of
  `if (pStartWalk && GetMoveState() == ...)`. The original keeps `&m_eMoveState` in a register (`add.w r5, r9,
  #0x450`, then `ldr r0, [r5]` at the next two reads), which only happens when the read comes before the pointer
  test: jump threading leaves a phi of the same address twice, and CodeGenPrepare won't sink it
  (`docs/symptoms/member-test-nested-first-keeps-its-address-in-a-register.md`). This one change gave the original's
  register allocation (pStartWalk in r10, pSprint spilled) and its tail placement. The line table backs it:
  `SetMoveState` at 1508 is two tabs deeper than the `if` at 1505, whose compare has the `if`'s column.
- A **logic fix**: `else if (pIdle == NULL) CAnimManager::BlendAnimation(..., ANIM_STD_IDLE, 4.0f)` is the `else` of
  the turn-on-the-spot block (column 11 at 1382 is `else if(`). The draft also blended the idle animation after
  turning.
- The tired idle: `if (CClothes::GetDefaultPlayerMotionGroup() == ANIM_PLAYER_FAT_PED) pIdleTired = Blend(...FAT...);
  else pIdleTired = Blend(...STD...); pIdleTired->SetFlag(ASSOC_RUNNING);` (lines 1397, 1400, 1401; the call's column
  is the assignment's), not a ternary argument
  (`docs/symptoms/if-else-assignments-instead-of-a-ternary-argument.md`).
- **FAKEMATCH (#1042):** `(pLeft->GetBlendDelta() <= 0.0f & pLeft->GetBlendAmount() < 1.0f)`, the same for pRight.
  The original's amount test has no row of its own (a line-0 row at its block start), as when CodeGenPrepare splits
  an `and`. But its `delta <= 0` branch carries the `&&`'s column, which `&` doesn't give
  (`docs/symptoms/bitwise-and-split-back-by-codegenprepare.md`).

**Learned:**

- A statement deeper than its `if` can hide a real `if` whose test was threaded away (here a pointer test known on
  every path). Before calling extra tabs "an empty block", write the test there and compile.
- A whole-function register allocation difference can come from a single address. Compare the `add rX, rBase, #off`
  instructions of both (anno.py) before chasing weights.
- IR surgery that swaps one branch's successors (with the inverse predicate) tests a block-placement tie in seconds,
  and the line-0 rows then told how the original got there.
- The assertions build (`cc-debug.sh`) gives the same code as clang.exe and compiles PlayerPed.cpp in about a second,
  inside the sandbox: variant sweeps are cheap.

**Next:** `HandleTapToTarget` (2296 vs 2288) is the only function keeping the unit in `wip/`. Its fPct `if` (3203,
column 14) is one tab deeper than the fPct line: try the SetRealMoveAnim lesson (a real nested test). Then
`ProcessControl` (same size, block-placement tie) can go in `config/nonmatching.csv` and the unit can move to `src/`.
