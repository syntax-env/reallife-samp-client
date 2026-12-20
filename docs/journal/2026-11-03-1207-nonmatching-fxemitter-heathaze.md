# Nonmatching #1206: RenderHeatHaze, third pass

## Done

- `FxEmitterBP_c::RenderHeatHaze` is still same size, 0.970 by mnemonic. The raster test is now
  `pRaster != pNewRaster`. That is the order in `Render`, and the arm64 build has it: `cmp x21, x24` with the loaded raster
  second. The change makes no difference on armv7.
- With that change, a cut-down aarch64 compile of `fxEmitter.cpp` (ndk-clang, cc.sh's flags with `-ffp-contract=fast`,
  aarch64 sysroot) gives `RenderHeatHaze` instruction for instruction and register for register the same as
  `lib/arm64-v8a/libGTASA.so`, apart from GOT offsets. The IR is very likely the original's. The remaining armv7 register
  difference shows on armv7 only.
- `make`: identical.

## Learned

- On a function where armv7 differs only in register allocation, diff it against the arm64 build first. One differing
  `cmp` on arm64 showed an operand order that armv7 can't show.
- Branch weights at the IR level: give each `br i1` of the optimised `.ll` extreme `!prof` weights in turn (1:64 and 64:1),
  then recompile with `-Xclang -disable-llvm-passes`. That covers every single-branch-weight hypothesis in ~3 minutes. No
  single branch fixed this function (best 0.927).
- DWARF clue, not explained: the original's `pNewRaster` is in r8 (the hoisted zero) over the whole loop body, and
  `pRaster` stays in r10 past the `mov r6, r10` copy. So r6 is a separate vreg (an uncoalesced phi copy), not a split. Ours
  coalesces pRaster, the loop phi and pNewRaster's copy into one interval. A `dbg.value(null)` added to the preheader at
  the IR level changes nothing.
- No effect (the code was byte-identical): colour stores in any order, in a block, or duplicated in both branches of an
  if/else; `pNewRaster = NULL` before the loop, or the declaration left uninitialised; an `else` that assigns pRaster
  (worse); `clang.exe` under wine gives the same as cc-debug.

## Next

- Look at the armv7-only side. Find out why the original keeps the `pRaster` → loop-phi copy uncoalesced (r10 → r6).
  Start with `-debug-only=regalloc` around `%vreg481 = COPY %vreg1`. Also look at the r8 location of `pNewRaster`: a
  `DBG_VALUE` that refers to a zero vreg.
