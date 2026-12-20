# 2026-11-04: FAKEMATCH cleanup by compiler traces: audio, streaming (#530, #891, #731, #1381)

## Done

- **#891 `RequestPedConversation`: closed as the original's shape, contents undecidable.** `-print-after-all` plus
  `-debug-only=simplifycfg`: the early `ret` (890:34) comes from `SimplifyCondBranchToTwoReturns`, called from
  `SimplifyCFGOpt::SimplifyReturn`, in the SimplifyCFG after TailCallElim in the post-inline pipeline. Once the
  then-side is empty, it is merged into the return block, which leaves `br %c, %cleanup, %cleanup`. The new `ret`
  takes the branch's location. This needs the then-side to empty only after inlining, so that it survives the early
  SimplifyCFG, and the return block to be pure by then. Three different dead contents (a `RelativePosition` store
  under one test, a discarded `(p1 - p2).MagnitudeSqr()` under an `||`, a store of one position) match armv7 and
  arm64. An empty then-side (608 bytes) or a call that isn't inline (632) doesn't. The FAKEMATCH tag is now an
  evidence comment.
- **#731 DummySlot: not solved, pass pinned.** Clang evaluates ARM call arguments left to right (only the MS ABI
  reverses them), so the original had an earlier read. The pre-inline EarlyCSE CSEs the argument's load onto it.
  Values computed and discarded work (`!= -1`, `!x`, a `&&` range check). `(void)x;`, an empty inline function's
  argument and `?:` don't. FAKEMATCH comments updated.
- **#1381 CompareRequest: not solved, ranks pinned.** The ranks tie structurally (b > end and a > end are both the
  end GEP's rank + 1), so only the leaf order can break the tie. A `||` chain can't give the needed tree.
  `A || B | (C || D)` also matches both builds, but its branch row has the same line-table objection.
- **#530 pedless `Initialise`: not solved; the 3-store lead is ruled out by arithmetic.** MemCpyOpt's
  target-dependent branch separates armv7 and arm64 only for 3 plain stores over 4, 5 or 9 bytes. Three byte stores
  cover at most 3 bytes, and the only wider neighbour (`m_bFemale`, i16 at 0x96) would give a word store at 0x96.
  Six orders that move `m_bForceAudible` out of the bools miss, as does an if/else that would give it no location
  (SimplifyCFG hoists it before MemCpyOpt).

## Learned

- A `ret` in the middle of a function at an operator's column is `SimplifyCondBranchToTwoReturns`. The column is the
  surviving branch's: for a folded `&&`/`||` chain, the first operator's.
- `DwarfDebug` writes a `0:<previous column>` row for an instruction with no location at the top of a new machine
  block. The blocks SelectionDAG splits off an `or`/`and` branch condition seem to have no location, which would
  explain CompareRequest's `0:85` row (**unconfirmed**: check the split blocks' DebugLocs with
  `-print-machineinstrs`).
- Reassociate's ranks are structural except for loads and calls. Two compares against the same value always tie, and
  then `LinearizeExprTree`'s leaf order (the root's direct leaves first) decides.

## Next

- #530: the armv7 DAG needs the bools as two chained stores (word, then byte at 3089:19 or with no location).
  MemCpyOpt can't be the cause. Look for a pass between MemCpyOpt and ISel that splits a 5-byte memset (none known in
  LLVM 5), or a store that escapes MemCpyOpt's scan.
- #1381: find what besides SimplifyCFG could build `or(B, ...)` while B's `||` branch survives (InstCombine on
  selects, JumpThreading), or B reading a value ranked above the end GEP.
