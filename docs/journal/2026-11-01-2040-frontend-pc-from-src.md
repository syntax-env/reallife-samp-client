# Frontend_PC.cpp builds from src/: DrawControllerBound's TopBox uses ListSelection (#57)

**Done**
- `src/Code/FrontEnd/Frontend_PC.cpp` (from `wip/`, 20/20; closes #57). `DrawControllerBound` (1944 -> 1948 bytes)
  matches: TopBox is `StartingYPos + ListSelection * NewLineSize + 1` inside the `ListSelection == OptionProcessing`
  test. The same code apart from the counter phi's use-list order, which sets LSR's base (StartingYPos + 1).
- DWARF and line-table fixes in the same function, none of which changes the code: `textcolour` is 255 before the
  TopBox test and 0 after it (its location list); a second `OptionProcessing = 0;` before line 1067's call (a
  constant range in the tail-call path); cases 36 and 37 as if/else, not ternaries (no register location for the
  select); the `OptionProcessing == ListSelection` block moved out of the `!= -1` branch, with FET_EIG as its `else`
  (line 1248's columns, and the -1/-2 paths loading ListSelection on line 1248). `tools/dwcmp.py --loclists` and
  `--frame` pass for the function.
- `UserInput`'s `static Int8 oldOption` is initialised to -99 (`.data` has 0x9d): the move to `src/` needed it.

**Learned**
- Why every earlier shape failed: Reassociate relinks the TopBox `mul` (so it is first in the list), LoopRotate's
  SSAUpdater rewrites uses in list order (so it ends last), and the latch's trivial phi exists because the walks for
  earlier uses cache blocks (`SSAUpdaterImpl`'s `AvailableVals`): removing it at InstCombine relinks the increment.
  Nothing up to pass 811 can leave the `mul` newer than the increment; something after it has to relink the `mul`.
  GVN's equality propagation does, when the multiplication starts from the other side of the guarding `==`
  (`docs/symptoms/equal-variable-in-a-guarded-block-sets-the-lsr-base.md`).
- A `dbg.value` after a tail call is dropped (`docs/symptoms/dbg-value-dropped-after-a-tail-call.md`).
- Line 1248's second `&&` operand is unconfirmed: anything false for -1 and -2 that folds after the `!= -1`/`!= -2`
  tests gives the same code (the draft uses `OptionToDisplay != -1 && OptionToDisplay != -2`).

**Next**
- `CheckRedefineControlInput`'s FAKEMATCH (#847) stays.
