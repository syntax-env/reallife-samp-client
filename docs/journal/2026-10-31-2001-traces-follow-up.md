# Debug traces follow-up on TaskCarUtils (#171) and Stats (#133): no byte change

## Done

- Followed up the three near-misses of `2026-10-31-1852-debug-traces-taskcarutils-stats.md` with the
  assertions-enabled compiler (`build/clang-r15c-build/cc-debug.sh`, ~0.3 s per compile of a one-function extract)
  and IR surgery. None matches; the drafts' first comments say what each experiment gave. No source change.

## Learned

- **`GetNearestCarPassengerDoor` (1092/1008):** the previous entry's reading was wrong. The original also leaves the
  first tandem door's `bFreeDoor` phi `i8` and normalises it once (`cmp r5, #0; it ne; movne r5, #1` at 0x507768); the
  difference is where the trunc sits: in the original, in one block that the second door's three failing tests (and
  the threaded passenger test) branch to, which also loads that door's 999.0 defaults; in ours, in each failing test's
  block, before its branch. IR surgery that joins the three failing edges in a block that survives the first
  SimplifyCFG gives 1012; so does `if (A && B && C) {...} else {...}` with an else that only stores to promoted locals.
  The line table doesn't support that shape (three lines two apart, like nested ifs), so it isn't used.
  `docs/symptoms/bool-phi-web-sliced-from-a-later-merge.md` is corrected.
- **Branch columns:** clang gives the last branch of an `if`'s condition the column of the enclosing `&&` (the RHS of
  an `||` that is an `&&`'s LHS is emitted outside the `||`'s `ApplyDebugLocation` scope, inside the `&&`'s:
  `CodeGenFunction::EmitBranchOnBoolExpr`), else the condition's start (`LexicalScope` in `EmitIfStmt`). The
  original's last branches at 95:68, 97:71, 99:88 (and the same at 78/80) are past the end of the draft's lines and
  don't fit either rule yet; worth decoding, as they say how the door tests were written.
- **`ConstructStatLine` (11824/11920):** IR surgery with `!prof` on the frontend IR (`-S -emit-llvm -Xclang
  -disable-llvm-passes`, add `branch_weights`, compile the `.ll` with the full pipeline) shows that only the loop
  body's first test (`show || GetStatValue(...) > 0.0f`) moves the -99/Index spill weights much: `show` is an
  unsigned char, so BranchProbabilityInfo's zero heuristic makes it 20:12 likely; at 16:16 the -99 outweighs Index
  and the function has the original's 3344 instructions (11908 bytes). No weight gives 11920, and the original tests
  `show` with `ldrb`/`cbnz` like ours, so the source difference behind it isn't found. SafeToShowThisStat's branch
  weight is lost (it's inlined and jump-threaded).
- **`GetPositionToOpenCarDoor` (904/908):** iOffsetType's lexical block (line 893) covers the whole non-bike branch
  from line 883; lines 894/898's `||` columns (29, 34) fit the chain one tab deeper than the draft's, with an explicit
  `else if (iDoor == CAR_DOOR_RR || iDoor == CAR_DOOR_LR)`. The chain in a bare block, or inside the else of the 101
  test (912/916), doesn't help.

## Next

- #171 GetNearestCarPassengerDoor: a source shape that gives the second tandem door's failing tests a shared block
  (and fits three lines two apart); decode the branch columns 68/71/88 first.
- #133 ConstructStatLine: what makes the `show` test 50/50 in the original (or another combination of weights that
  gives 11920): the loop body's other branches' weights in combination, the switch case lists.
- #171 GetPositionToOpenCarDoor: the 883:75 orr and the depth of lines 894-898.
