# 2026-10-30: Code/Core Stats second pass in wip (#133)

## Done

- `wip/Code/Core/Stats.cpp`: 50 of 51 functions match (39 before). Only `CStats::ConstructStatLine` is left; it is
  96 bytes short, so it can't go into `config/nonmatching.csv` and the unit stays in `wip/`.
- `LoadActionReactionStats` matches through a FAKEMATCH (#675), which also fixed the eight functions that only
  differed in a branch offset to `CheckForStatsMessage` (`ModifyStat`, `IncrementStat`, `DecrementStat`,
  `SetNewRecordStat`, `ProcessReactionStatsOnIncrement`/`Decrement`, `RegisterFastestTime`, `RegisterBestPosition`).
- `UpdateSexAppealStat` and `GetFatAndMuscleModifier` match without workarounds.

## Learned

- `LoadActionReactionStats`: the original's `'#'` edge carries loop branch weights. Backend-only IR experiments
  (`-S -emit-llvm`, edit the switch's `!prof`, `tools/cc.sh --c f.ll f.o -Xclang -disable-llvm-passes`) showed
  that default:'#':0 weights of 1:30:1 give the original's 200 bytes, which pointed to an inner loop. An inner
  `while (*pLine == '#')` with its own `LoadLine` matches, but the line table has one `LoadLine` and the test on one
  line. The likely real source is LoopSimplify's `separateNestedLoop` (a header PHI that only the `'#'` edge leaves
  unchanged); `c_num` (`DW_AT_const_value 0`) and line 2068 (an `if (` at two tabs that loads `num` and leaves no
  compare) are the leads (`docs/symptoms/comment-line-test-after-the-loop-body.md`). Also note ARM's `addIRPasses`
  runs SimplifyCFG again, so a hand-written two-branch IR still becomes a switch in the backend.
- `GetFatAndMuscleModifier`: the named constants are non-const function statics. The DWARF shows it: plain `float`,
  no location, listed before `fModifier`, and no lexical blocks for the cases (so no braces; a static can be jumped
  over). The clamps then stay branches and tail-merge across cases. The jump and take-damage multipliers are
  negative with `+=` (operand order of the `fadd`). The line table's columns suggest `fModifier -= MULT*(...)` forms
  in every case, but those break the BMX sprint and in-air cases, so the others keep the draft's expressions
  (`docs/symptoms/function-static-tuning-values-keep-clamps-as-branches.md`).
- `UpdateSexAppealStat`: the block-local `_SexAppealTotal` (line 2401) is a saved copy of the total. With it, both
  `usingSexCheat` stores sink into one block (`docs/symptoms/block-local-copy-sinks-flag-stores.md`). The swapped
  0.3/0.1 literals came from a case label on the default group that SimplifyCFG removes, moving the last case into
  its slot (`docs/symptoms/case-label-to-default-reorders-literal-pool.md`). Which value (0, 8) is **unconfirmed**:
  both give the same code.

## Next

- `ConstructStatLine` (register allocation): the original keeps `Index` in a stack slot and -99 in `r8`
  (rematerialised after `r8`'s other uses); ours keeps `Index` in `r9` and rematerialises -99. The loop text agrees
  with the line table's columns. Look for an IR difference that changes spill weights (block frequencies of the
  `Index == LineID` tests, the macros' shape) before trying register-level tricks. Once it has the original's
  size, it can go into `config/nonmatching.csv` and the unit can move to `src/`.
- #675: find the real source of `LoadActionReactionStats`'s inner loop.
