# 2026-11-02: nonmatching.csv, the RenderWare entries

## Done

Worked the `RWMBR/` rows of `config/nonmatching.csv` (17 functions in 14 objects at the start; the game-code rows
were sweep 8's). Five functions match and left the CSV (`make` identical), closing four objects' rows:

- `_rwPluginRegistryGetSize` and its inlined copy in `_rwPluginRegistryWriteDataChunks` (`batkbin.cpp`): `thisSize`
  is declared at the top of the `while` body (its DWARF block is the whole body, `+0x16..+0x30`) and assigned in the
  `if`; declared with its initialiser inside the `if`, SimplifyCFG speculated the add. Symptom
  `loop-local-declared-in-the-if-speculates-the-add.md` (the reason is unconfirmed).
- `_rwES2fgets` (`es2bafsys.inl`, in `bafsys.cpp`): `while (numRead < maxLen-1)` with the read test, `numRead++`
  before the `'\r'` test (line order) and `numRead--` in the `else` of `if (charRead != '\r')`; numRead's location
  list has the original's gap at the `'\n'` compare. Symptom `else-decrement-after-unconditional-increment.md`.
- `RpGeometryAddMorphTargets` (`bageomet.cpp`): the copy's columns give `src = (RwUInt8 *)morphTarget + (mtsize *
  geometry->numMorphTargets) - 1;`, `dst = src + (sizeof(RpMorphTarget) * mtcount);`, `*dst-- = *src--;`, with the
  three locals at the top of the `if` body. Symptom `byte-copy-columns-show-the-pointer-form.md`.
- `RpGeometrySortByMaterial` (`bapipew.cpp`, the literal pool order): the pointer tests as `p == NULL` (`!p` swaps
  the branch's successors, and the pool follows isel's reverse post-order); line 351's `||` at column 29 confirms
  the second test's form. Symptom `not-pointer-test-swaps-the-failure-blocks-pool-order.md`.

Notes added to the rows of `_rwOpenGLGetRasterFormat`, `_rwResHeapRealloc` and `RpGeometryCreate` (below).

## Learned

- The line table's columns pin down RenderWare expressions as well as game code: with 4-space indentation, a
  statement at depth d starts at column 4d+1, `if (` puts the condition at 4d+5, and each binary operator has its
  own column (a compound assignment's at the `+=`, the inner `+` at its own). The multi-line conditions of
  `RpGeometrySortByMaterial` (286-288) also fit `((flags & rpGEOMETRYNORMALS) == rpGEOMETRYNORMALS)` at 286, but
  that spelling changes the code (4 bytes shorter), so it isn't used.
- `es2bafsys.inl` is tab-indented in the original (column 2 for a depth-1 statement), unlike the rest of RenderWare.

## Next: the remaining RenderWare entries, ranked

1. `RpGeometryCreate` (0.915): ARM's pre-RA load/store optimizer pairs ours `numMorphTargets`/`numTexCoordSets` stores
   into an `strd`; statement order (six orders tried, with the `memset(geometry->texCoords, ...)` the line table
   suggests at 2101) changes nothing. Something that keeps the two stores apart in the block (or in another block).
2. `_rwOpenGLGetRasterFormat` (0.986): the IR is the same `or (ne, ne)` with the error as true successor; the
   polarity comes from codegen's probabilities. Look for what makes the error edge likelier in the original
   (`-mllvm -debug-only=branch-prob`).
3. `_rwResHeapRealloc` (0.986): `block->size = size;` after the fixup matches the absorb path but tail-merges the
   split path's store (560 bytes); look for what keeps the split path's `str` in its own block.
4. `MatFXMaterialStreamRead` (0.997): phi copy order `r5 = NULL` vs `r11 = sp+0x28` in the not-found path of the
   inlined `MatFXGetData`.
5. `RxLockedPipeUnlock` (0.990): lines 1766-1769's columns (31, 34) don't fit our statements; the block-size sums are
   written differently in the original (the `nodeTerm` test at 1920 already has the right form, `NULL != ...`).
6. `RtTileRender`, `RpClumpStreamRead`, `_rwOpenGLNativeTextureReadD3D8` (register allocation),
   `RQ_Command_rqSelectShader`, `RwResourcesAllocateResEntry` (GOT loads hoisted differently, 0.86 by mnemonic),
   `_rwPalQuantMatchImage` (FAKEMATCH, 0.48).
