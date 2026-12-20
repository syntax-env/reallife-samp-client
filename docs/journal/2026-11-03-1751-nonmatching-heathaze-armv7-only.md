# 2026-11-03: Nonmatching #1206: RenderHeatHaze, fourth pass (the armv7-only side)

## Done

- `FxEmitterBP_c::RenderHeatHaze` is still the same size, 0.970 by mnemonic (26/27 in `fxEmitter.cpp`). `make`:
  identical. The source now has `(float)prtPtr->m_zRot` (line 1405's columns: the conversion at 31 and the `*` at 45).
  This doesn't change the code. `Render`'s line 816 has the same columns.
- I compared the columns of every line of the original with ours. Apart from formatting they agree with our text:
  `if(` with no space on the raster test, `=` aligned in the `pPrtMat` assignments, every `RenderAddTri` argument on
  its own line, the colour stores and `RwV3dScale` one column deeper than their block. They show no other casts or
  other expressions. The `RotateVecAboutVec` line's column 68 fits a macro for the angle, but `Render` matches with
  the same text, so I left it.

## Learned

- IR-level sweeps on the optimised IR (`-Xclang -disable-llvm-passes`) that leave the code at 0.970, or make it
  worse:
  - use-list orders: all 82 `uselistorder` directives of the function (from `-Xclang -emit-llvm-uselists` and the
    NDK's `llvm-dis -preserve-ll-uselistorder`), each one deleted, reversed or shuffled twice;
  - shuffles of the pure instructions that respect their dependencies, in the preheader, the entry and RenderBegin
    blocks, and 9 loop-body blocks;
  - 1, 2 or 4 inline-asm instructions of padding in every block (the count never mattered);
  - branch weights on the texture-ID switch (60 combinations).
  So interval sizes and value order don't steer this allocation. Padding changes the code only where it stops branch
  folding from merging blocks (the texture-load blocks, RenderEnd's `if`).
- Greedy, ours: `vreg481` (pRaster coalesced with the header and latch phis) gets r6 and is spilled. Late in the run,
  the 1.0f rematerialised in the RenderAddTri block (`vreg600`) evicts the zero (`vreg120`) from r8, and the zero is
  then split. The original keeps the zero in r8 for the whole loop and the 1.0f in r9. pNewRaster's dangling null
  `dbg.value` is resolved at that zero in the preheader in both builds. That is why the original's location for it is
  r8; it isn't a separate clue.
- The original stores g_pRaster before g_pMatrix in the first RenderBegin. Our pre-RA MIR has g_pMatrix first, and so
  does the original's loop copy. The order comes from the post-RA scheduler (ours reloads pRaster from the stack), so
  it follows the allocation and isn't a cause. The `mov r6, r10` there fits a greedy split of the coalesced interval as
  well as an uncoalesced copy: the DWARF can't tell them apart.
- No effect at source level: NULL initialisers or split declarations on pSysMat, pPrtMat, camMat, prtPtr and pRaster
  (mem2reg's single-store path); `pNewRaster = NULL` after the first RenderBegin; RenderBegin(pNewRaster) before the
  assignment; prtPos at function scope.

## Next

- No source lead is left on my list. Two places it could still come from: something outside the function's IR (a
  callee declaration's attributes), or a block structure that branch folding merges after allocation, which the
  padding sweep only touched.
