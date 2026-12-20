# 2026-11-06 03:56: closing passes for RWMBR/SDK/driver (2/3) and world (4/5) (#1477, #1498)

## Done

- Worked both chunks' units down to what `tools/cuenums.py` and `tools/dwcmp.py -a --types --inlined` leave, with
  the bytes unchanged on both architectures. Most differences were locals the original declares and our source
  folded away: plugin wrappers' `plug`/`offset`/`valid`, the extension callbacks' typed pointers, and unused locals of
  compiled-out code (fog setup, pixel write-back, a comparator's four indices). Others were declaration order.
- The leftovers and why they stay are in the PR (#1477's `__dbFunctionName`, native's three enums from the cut
  world-sector stubs, two location-list hints, and one declaration order that changes registers).

## Learned

- A `calls-missing`/`calls-extra` pair for the same callee at shifted lines can be a **linkage** difference: native's
  `ReadInt`/`WriteInt` were `static` in our source, but the DWARF names them `_Z7ReadIntP8RwStream` with
  `DW_AT_external` and `DW_AT_inline`. As `inline` (external linkage, no out-of-line copy left) every inlined call
  paired up, bytes unchanged.
- A function can be inlined into itself: d3d8tex's `_rwD3D8PixelToRGB` has an inlined copy of itself at line 263 with
  `format = 1280`. The source is `case rwRASTERFORMATDEFAULT: return _rwD3D8PixelToRGB(rgbOut, pixel,
  rwRASTERFORMAT8888);`. The copy's code merges with the 8888 case's, so the jump table sends both cases to one block.
- An inlined parameter's location list can show a test that left no code: `OpenGLRasterAllocatePixelsAndPalette`'s
  `allocatePixels` was `const=1` in the original and `const=0` in ours until the body was wrapped in
  `if (allocatePixels)`.
- Declaration order isn't always free: bapipew's `RwInt32 i, j;` before `currentIndex` changes the registers,
  although the original declares `currentIndex` first. The same goes for moving `_rpGeometryNativeSize`'s native path
  into a block. Both were left as they were, with notes.

## Next

- The other open RenderWare intent issues (#1495, #1489-#1493) and #1533/#1500, as their Released comments list.
