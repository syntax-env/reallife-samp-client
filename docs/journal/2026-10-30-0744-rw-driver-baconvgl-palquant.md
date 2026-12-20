# 2026-10-30: RWMBR driver baconvgl and palquant from source (chunk #8)

**Done:** moved the last two units of chunk #8 from `wip/` to `src/`: `driver/mbr/baconvgl.cpp` (5/5) and
`driver/common/palquant.cpp` (10/11; `_rwPalQuantMatchImage` is same-size in `config/nonmatching.csv`, its height
loops marked FAKEMATCH, cleanup issue #712). `make` stays identical.

**Learned:**
- `_rwOpenGLRasterSetImage`: the select of both depth tests comes from `rasterPalSize` set by an `if`/`else` (line 655,
  column 16 is the `&`) and the condition `((imageDepth != 4) && (rasterPalSize == 16)) || ((imageDepth != 8) &&
  (rasterPalSize == 256))` over lines 665/666 (both `!=` at column 22, the `&&` at 28). The remaining 14 bytes were
  `OpenGLRasterNormalSetImage`: the DWARF's lexical blocks have `col`, `imgPixelsCur`, `rasPixelsCur` locals; without
  the `col` pointer the palette index is reloaded after each byte store. The function also has `palQuantInitState`.
- `assignindex`/`addvolume`: the line table shows `depth--;` before a top-level loop and a leaf test whose `depth == 0`
  must sit in a nested `if`; in one `&&` chain the first SimplifyCFG merges it into the `da` test and Reassociate moves
  it ahead (traced with `-print-after-all`).
- `AllocateToLeaf` is tail-recursive in the source (line 112 is an `if` at the body's indentation, 128 the `return`);
  TRE makes it inline and unroll without `inline`.
- `_rwPalQuantResolvePalette`: the counter/pointer register swap was the declaration order on one line (a brute force
  over the 120 orders of `numcols, uniquecols, i, next, k`; 20 match, `i, k, next` with `k` before `next` among them).
  The line table also shows its quantising half in an `else` (indent 8) and `kk = ExtractNodes(...)`.
- `_rwPalQuantMatchImage`: the line table has `while (height--)` (959:30); that is 900 bytes, the original 892. Only
  `for (height = img->height; height; height--)` in all four sections gives 892; nothing tried fixed the register
  allocation (see #712).

**Next:** #712. Symptoms staged in `docs/symptoms/`.
