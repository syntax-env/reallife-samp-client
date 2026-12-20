# 2026-11-04: FAKEMATCH cleanup by compiler traces: PedIntelligence, Ped

Batch: #1127 (`CPedStuckChecker::TestPedStuck`), #1126 (`CCollisionEventScanner::ScanForCollisionEvents`), #1319
(`CPed::PositionAnyPedOutOfCollision`). Compiler-trace round: find the deciding pass and its input, then the source.
No FAKEMATCH removed; the three comments now name the decision. `make` identical on armv7 and arm64.

## Done

- **#1127**: the IR property is now pinned. On the natural `else m_nStuck = 1;`'s optimised IR (round trip with
  `tools/cc-debug.sh ... -emit-llvm-uselists`, `tools/irfunc.py`), moving the `= 1` block (`if.else154`) right before
  the `m_nStuck == 0` test's block gives the original's 1972 bytes; also dropping that store's `!dbg` gives the
  original's line-0 row for `movs r0, #1` (ours `0:17`, the original `0:8`: the column of the row before). The decision
  is `BranchFolder::TryTailMergeBlocks` (BranchFolding.cpp:893-932) in its first run, before block placement: it
  gives the common `strh` tail to the join's layout predecessor (`PredBB`), and at that point the layout is the IR's
  block order. A store with no location in a new block right before a join is what SimplifyCFG's
  `SinkThenElseCodeToEnd` makes when it sinks identical stores from different lines (`getMergedLocation` gives none
  unless both locations are identical; `SplitBlockPredecessors` inserts `.sink.split` right before the join,
  BasicBlockUtils.cpp:435). So the original had a second `m_nStuck = 1` on another line (or an inlined copy: another
  `inlinedAt` also makes the locations differ); where is open, and so is the test's line-0 `ldrh`. Symptom:
  `docs/symptoms/line-0-store-before-a-join-is-a-merged-store.md`.
- **#1126**: the decision is `SinkThenElseCodeToEnd` / `canSinkInstructions` (SimplifyCFG.cpp:1430, 1683) in the
  first SimplifyCFG after inlining (the one right after Value Propagation in `-print-after-all`). Before it the join (`if.end91`) has
  exactly the three arms as unconditional predecessors and each arm ends `load speed.z; fmul; fadd`, so it sinks those
  three. It sinks nothing when an arm's last non-debug instruction differs (the assume, a `lifetime.end`), the join has
  a second conditional predecessor (or a predecessor ending in anything but `br`/`switch`), or the sum has a second
  use. Allocas still alive at that point are only those that escaped into out-of-line calls (`bBoxCentre`,
  `ref.tmp54` for `CMatrix * CVector`, `vecHitOffset` for `Normalise`), all scoped to the whole player block (the
  DWARF has no block for any arm), so a scope ending in the third arm isn't it. Not solved.
- **#1319**: the decision is SROA's: `SROA::runImpl` pops the entry block's allocas from the back of its worklist and
  `PromoteMem2Reg::QueuePhiNode` inserts each phi at its block's front, so the loop header's phi order is the reverse
  of the promotion order; every extra alloca that reaches the post-inlining SROA shifts it. Before inlining every
  default-constructed `CVector` local still escapes into the `CVector()` call, so `vecDiff` and the best positions are
  all in that batch. A dead `vecDiff = CVector(0.0f, 0.0f, 0.0f);` at four places (before `vecOldPosition`'s
  assignment, at the end of the outer loop, before the `+=`, before `SetPosition`) and a dead
  `vecDiff = vecPosition - GetPosition();` after `fDistance`'s line all match armv7 and arm64, give the FAKEMATCH's
  line rows exactly and a clean `tools/dwcmp.py --loclists --frame --inlined --scopes --types`. Put before
  `fDistance`'s line instead, the `vecDiff = vecPosition - GetPosition();` adds an inlined `operator-` the original
  lacks. Undecidable from the binary
  among these; the FAKEMATCH stays.

## Learned

- `-print-after-all` with `-filter-print-funcs` also prints callees' copies in CGSCC passes; split the dump at
  `*** IR Dump After` and keep the first `define` of each.
- A store's constant (`movs`) takes the store's location in SelectionDAG, so a line-0 constant before a plain store
  means the IR store itself had none.

## Next

- #1127: find the second `m_nStuck = 1` (another line or an inlined copy) whose merge leaves one store before the
  test, and why the test's `ldrh` has no location.
- #1126: an instruction that survives SROA, EarlyCSE, JumpThreading and CVP at the end of an arm and leaves no code.
- #1319: pick one of the equivalent forms (the maintainer's call) or leave the FAKEMATCH.
