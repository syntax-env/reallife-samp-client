# RenderWare driver: baintogl from source (chunk #9)

## Done

- `src/RWMBR/SDK/driver/mbr/baintogl.cpp` (moved from `wip/`): 18 of 19 functions match; `_rwOpenGLGetRasterFormat`
  is the original's size and is in `config/nonmatching.csv` (one branch polarity in its z-buffer case). `make` is
  identical. `basprigl.cpp` wasn't touched this session (still 4 of 8 in `wip/`), so chunk #9 stays open.

## Learned

- `_rwOpenGLRasterLock`'s texture case differed from the draft in its logic, read off the line table and the code:
  palette formats get `bytesPerPixel = 1` (no error), the pixel-format switch's default is the error (line 694),
  `originalStride` is declared at line 701 from `raster->stride`, the inlined allocator tests
  `(raster->cType & rwRASTERTYPEMASK) == rwRASTERTYPENORMAL` for the power-of-two size (line 163, column 26 is
  `cType`), and the camera case offsets with `raster->stride`, not the parent's. `if (raster->cpPixels == NULL)
  return TRUE;` as its own statement after the allocation block (not `else if`) stopped GVN-PRE from turning the
  `originalWidth` copies into pointer phis (the original's `ldrd`/`strd`).
- Lookup-table holes, `&&` operand order with a null test, and an inlined switch's table lost to jump threading:
  three new files in `docs/symptoms/`.
- baintogl.cpp mixes indentation: RenderWare's code is 4-space (switch at column 5, case bodies at 13), Rockstar's
  mip-generation code in `_rwOpenGLRasterUnlock` and `GetRQFormatForRaster` is tab-indented (columns 2, 7, 10...).
  Count columns per region before reading operators off them.
- `_rwOpenGLRasterUnlock` matched once (all from the line table or the DWARF scopes): `rasExt` is declared in the
  outer block before the locked-for-write test (DWARF: line 832, outside `f`'s block; inside it, the cFormat load and
  the RasterExtOffset load were scheduled the other way round); the 4-component store goes through
  `raster->cpPixels` (reloaded per pixel, line 896); `nextWidth` is halved before `nextHeight` (864/865); and the
  3-component loop indexes `srcPixel = (y * stride + x * 3) * 2` with the stores at `y * nextWidth * 3 + x * 3 + k`
  (found by a grid of index shapes; the other shapes gave integer row offsets instead of the original's row pointers,
  8-40 bytes off).
- In `_rwOpenGLGetRasterFormat` the case order is texture, normal/camera, z-buffer (lines 1037, 1056-1104, 1106), and
  the z-buffer's default format is a `switch (zdepth)` (line 1110, column 17; its case assignments have no rows of
  their own, they're phi copies).

## Next

- `_rwOpenGLGetRasterFormat`'s branch polarity (`config/nonmatching.csv`).
- `basprigl.cpp` as in its first comment; it's the last unit of chunk #9.
