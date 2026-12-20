# RenderWare nonmatching pass 4

RenderWare `config/nonmatching.csv` rows no pass had attempted: p2define (#1244), d3d8tex (#1241), RQES2Shader
(#1243), baresour (#1246), palquant (#1239).

## Done

- `RxLockedPipeUnlock` (p2define) matches; its row is gone (#1244). The DWARF's location lists drove most of it:
  `PipelineCalcNumUniqueClusters`' addresses are `RxClusterDefinition *` (a pointer constant gets a register
  location, not a const), `CalcUnlockPersistentMemSize`'s `blockSize` starts at 0, the final realloc size goes through
  `unlockEndBlockSize`, and each init failure sets `doneNodes` before its `break` (the tail-merged line-0 join),
  which also fixed the nodeTerm call's if-conversion. The block sizes are a FAKEMATCH (#1298): written the DWARF's way
  (accumulating into `depChaseBlockSize`, see the file) every location list matches but two registers of a later loop
  swap; the old naming gives the original's code.
- `_rwOpenGLNativeTextureReadD3D8` (d3d8tex) matches; its row is gone (#1241): the garbage copy loop is pointer
  increments (`pixels[0] = garbage[2]; ... pixels += 3; garbage += 4;`), the 888 conversion stores alpha first
  (line 612), the palette ternary is `== 0 ? 32 : 8` (the original's select polarity), and `rasFormat`/`i` sit in the
  DWARF's scopes (a second `rasFormat` at line 363, `for (RwInt32 i ...)` at 387).
- palquant: `GetIndex` has the DWARF's `result` local (no code change). The row's note and the file's first comment
  record that `while (height--)` aligns at 0.91 against the FAKEMATCH for loops' 0.69 (8 bytes long; the rest is
  register allocation).
- RQES2Shader: no code change; the row's note records the loop's single `ct` pop (below).

## Learned

- `tools/dwcmp.py --inlined` (PR #1295) found two of the leads above (`newAddress`, `blockSize`). A `const=4` for an
  inlined `GetIndex`'s `depth` at one call site (palquant) was a codegen artifact of that site, not a shape: a
  `depth--` form moves the other three sites the other way.
- Three new symptoms: `docs/symptoms/pointer-increments-give-indexed-addressing.md`,
  `one-assignment-per-break-keeps-a-call-branched.md`, `pointer-typed-local-has-no-const-location.md`.
- RQ_Command_rqSelectShader: the original has one inlined `RQ_PopFromQueue<unsigned int>` for `ct` (call line 469,
  the loop body's last line) whose ranges cover both the pop before the first test and the latch's pop, with both
  tests at 391:2. Ours pops twice (before an `if` and at a do-while's end). `while ((ct = pop) != RQCT_MAX)` and a
  `for (;;)` with a break are 8 bytes shorter. Not decoded.
- In p2define, ~40 DWARF-consistent groupings of the block sums (separate `+=` statements in every order, grouped
  terms, single expressions) were all further off than the one with the register swap.

## Next

- #1298: the block sizes' true shape (column 34 on line 1767 holds the multiplies).
- palquant: the while form's register allocation (dstpixels spilled at entry, width in r11, pq reloaded).
- RQES2Shader: what single-pop loop shape puts the pop at the body's end and the test at the top.
- baresour (#1246, not claimed): untouched this pass. `dwcmp --frame` gives our parameters stack locations that the
  original's DWARF lacks, although both spill them at entry.
