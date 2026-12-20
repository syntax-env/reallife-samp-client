# 2026-11-02: FAKEMATCH cleanup round 2, batch R4 (RenderWare)

## Done

- #712 / #1239 (`_rwPalQuantMatchImage`, `palquant.cpp`): matches with the line table's `height = img->height;
  while (height--)` loops and leaves `config/nonmatching.csv`. The unpacked loops are `while (width--)` with pointer
  walks (`&palette[*srcLinePixels++]`, `color = srcLinePixels++`, `*dstLinePixels++ = nodeIndex`), the packed ones
  keep `x` (for `x & 1`) but read `*srcLinePixels++`, and `dstLinePixels = dstpixels;` comes before the width.
  `tools/dwcmp.py --loclists --scopes --inlined --types --frame` is clean once `GetOctAdr`'s `cs` is an `int`.
- #254 (`_rxOpenGLAllInOneAtomicInstanceVertexArray`): one `if ((0 != numTexCoords) && ((0 != (locked & ALL)) ||
  (FALSE == reinstance)))` over lines 360-362, no bitwise `|`.
- #501 (`HAnimRead`, `rphanim.cpp`): no duplicated `else { return stream; }`; `void *ptr;` is declared at the top
  of the `if (pHierarchy)` block, where the DWARF has it (line 737), and assigned at line 760.
- #643 (`RQVector.h`): the default constructor is the identity in every unit (`RQVector() : x(0.0f), y(0.0f),
  z(0.0f), w(1.0f) {}`), `RQVECTOR_DEFAULT_IDENTITY` is gone, and `contrastAdd` is built with four zeros
  (`EmuRenderTarget.cpp`). Shared header: every unit still matches.
- #707 (`RtTileRender`): closed as undecidable from the binary; the FAKEMATCH tag became a note with the evidence.
- #484 (`RwIm3DSetTransformPipeline`): not solved, released with notes.

## Learned

- palquant: `x`'s location list only covered the packed loops (`=0 r2 =0 r6`), and the unpacked loops' increments
  sit at the width's column (1050:28, `while (` + 1), not at a `++`: those loops don't use `x`
  (`docs/symptoms/counter-missing-from-some-loops-location-list.md`). A pointer read as `*p++` has no location in
  the DWARF where an indexed one keeps the row register: that told the packed loops apart too.
- HAnimRead: the optimised IR with and without the `else` differs only in block order (the return-NULL block before
  the hierarchy store). Moving `ptr`'s declaration out one block, as the DWARF has it, gives the same order
  (`docs/symptoms/local-scope-orders-the-cleanup-blocks.md`).
- RQVector: the inlined constructor's stores carry `RQVector.h:29` columns 15 and 33, the `x` and `z` initialisers of
  a one-line tab-indented mem-initialiser constructor. A global of a class with a storing constructor is in `.bss`
  when it's built with all zeros (`docs/symptoms/storing-default-constructor-with-a-bss-global.md`).
- #254: the continuation lines' columns (361 and 362 start one column inside line 360's parentheses) make it one
  condition; the `numTexCoords` test is at the `&&`'s column (round 1's rule). `x & mask || !reinstance` there
  doesn't match: the explicit compares the columns show (`!=` at 361:14, `==` at 362:18) are needed. Our columns
  are one less than the original's on all three lines (a space inside the `if (`'s parenthesis, lost to
  clang-format).
- RtTileRender: `camera`, `tkGlobals.tileRenderType == rtTILERENDERSCALE` and `tkGlobals.imageStream == NULL` give
  the same bytes and DWARF (dwcmp clean); `tileCamera` keeps its test (+4 bytes) and the parameter's
  `tileRenderType == rtTILERENDERSCALE` folds at inlining (-4 bytes).
- RwIm3DSetTransformPipeline (#484): the line table's 1017:5 covers the return's reload and, by row continuation,
  the hoisted address and the store, so they may have no location of their own (merged). If/else forms with the
  store in each arm are sunk by the very first SimplifyCFG (before SROA) into the join, which keeps one gep per
  block (76 bytes). With a `return` in each arm (no common successor early on), SimplifyCFG hoists the address into
  the entry and the code is 64 bytes, the same but for the return's GOT loads scheduled after the store: InstCombine
  turns the then-arm's load/store pair into `i32` (the loaded value is only stored), so the two stores never merge
  before instruction selection.

## Next

- #484: find a source whose then-arm load has a non-store use (or whose stores merge before the first InstCombine)
  while both arms still begin with the address computation.
