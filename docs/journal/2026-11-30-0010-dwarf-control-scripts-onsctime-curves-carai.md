# 2026-11-30: DWARF of script3, script9, script13, onsctime, curves and carai

**Done:** locals, initialisers and blocks as the original's DWARF has them in six `Control/` units, bytes
unchanged on both architectures (see the pull request for the per-unit `dwcmp` counts).

**Learned:**

- A `=0 =1` location list where the draft has none, for a flag the cases set with `if/else`, is an initialiser at
  the declaration with the `else` branches dropped (`ProcessCommands500To599`/`600To699`'s
  `LatestCmpFlagResult`). A `const`-then-register list (`=1000 r3`, `=0x3f800000 d0`, `=2500 =20000 d0`) is the
  same: an initialised local that one `if` overwrites, not an `if/else` or a `?:`.
- An initialiser can cost rows elsewhere: `ProcessCommands1500To1599`'s `iDecisionMakerIndex = -1` gave the
  original's location list but 11 more disagreeing rows, so it was left out. Check the rows of every function a
  change touches, including the big command handlers.
- `CalcSpeedVariationInBend`: the declaration order shows in the DWARF's listing for locals on separate lines
  (`ReturnVal` before `DotProduct`).

**Next:** the `LatestCmpFlagResult` location lists of the big command handlers. Each `case` that sets it needs
checking against the original's ranges; `tools/lines.py` maps them.
