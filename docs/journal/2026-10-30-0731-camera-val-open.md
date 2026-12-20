# 2026-10-30: bacamval from source (#21)

## Done

- Promoted `bacamval.cpp` to `src/RWMBR/SDK/src/`: 3/3 functions match (`_rwCameraValOpen` was 244 bytes against
  240), and the linked library is byte-identical. Chunk #21 has no units left.
- Added RenderWare's image accessor macros to `baimage.h` (`RwImageGetWidth/Height/Depth`,
  `RwImageSetStride/Pixels`); the line table's columns show them (column 5 for the stride and pixel stores, the
  macro's column for the width/height/depth loads).
- No FAKEMATCH: the shape follows the line table and its columns.

## Learned

- The prologue placement wasn't about the test at the top: `RwImageDestroy(image)` at the end is written in both
  branches of `if (LogoRaster)`. Until branch folding merges them, the two calls only meet at the return block the
  early exit also uses, so ShrinkWrap's restore point is that block and the save point goes up to the entry
  (`docs/symptoms/prologue-before-early-exit-from-split-final-calls.md`). The tell was in the line table: the
  unconditional call after `itt ne; blxne` had no row of its own (merged tails lose their line).
- The same reading gave the resample block's shape: its `else` code is a line-0 row (two merged `else`s), so the
  source nests `if (resampledImage) { if (RwImageAllocatePixels(...)) ... else ... } else ...` instead of `&&`.
- The top is an early return (`if (LogoRaster) { return; }`): the load's column is the test's (9), and the body is
  at the function's indentation.
- `-print-before=` doesn't know the machine passes in this clang; `-mllvm -print-machineinstrs=shrink-wrap` prints
  the MIR shrink-wrapping sees.

## Next

- Chunk #21 is done.
