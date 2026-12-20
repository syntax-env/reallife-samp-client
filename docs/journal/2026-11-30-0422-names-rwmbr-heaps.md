# 2026-11-30: names in RWMBR's heaps, images and emulated lighting (#2815)

## Done

- Names ours (none of these units has an enum or constant "only in the original"): `p2heap.cpp` (the free block
  table's growth, alignments, least split, least heap and block), `resmem.cpp` (alignment, least block, least
  split), `baimage.cpp` (initial path and scratch sizes, the extension buffer) and `EmuLighting.cpp` (the light
  brightness scale and the GLint colour scale).

## Next

- The rest of RWMBR is mostly pixel format bit shuffling (`d3d8tex`, `RQTexture`, `DXTTextureSwizzler`,
  `RQES2ATCConversion`), data tables (`bacamval`, `rtcharse`, `ImplDebugging`) and shader text, which stay as they
  are. `EmuImmRendering.cpp`'s `32677.0f` (for `short` colours) looks like a typo of 32767 in the original: left as
  is, unconfirmed.
