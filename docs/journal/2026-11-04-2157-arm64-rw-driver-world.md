# 2026-11-04: arm64, the RenderWare driver and world units

**Done** (`make` and `make ARCH=arm64` identical, `config/nonmatching-arm64.csv` 8 rows shorter, 614 of 711 units link
from source on arm64)

- Link from source on arm64 now: `imrascnv`, `baconvgl`, `baintogl`, `basprigl`, `texcreate`, `bageomet`, `bapipew`,
  `native`. `p2define` goes from 24/28 to 26/28 and doesn't link yet (below).
- Nearly all of it came from reading the source text out of `tools/lines.py --cols` and `tools/locals.py`, the column
  arithmetic of the mixed-tails entry, with the tab width of each file. Per unit:
  - `imrascnv`: the raster conversions store alpha, red, green, blue (all four on one row, a macro in the original);
    `_rwRGBAFromImage32` has the DWARF's `useSize` and `cur`; `_rwImageFindNearestPaletteColor` walks `palette`.
  - `baconvgl`: every `x`-indexed copy in `_rwOpenGLImageSetRaster` walks pointers (32-bit `cmp w`, the pointers have no
    location); `format` before `imageDepth`; `image->height * image->width`.
  - `baintogl`: the frustum is `xoffset = -voffset->x * nearClip` and `-x + xoffset, x + xoffset` (columns 29/31, 22/35);
    `(size_t)` on the raster's size; `srcPixel`'s `lastWidth` makes it wrap, so the index isn't widened (100 instructions).
  - `basprigl`: the DWARF's `= 0` on `renderToSubRaster` and `success` and the order of its float locals.
  - `texcreate`: see FAKEMATCH.
  - `bageomet`: `vertexData`, `srcData` and `dstData` are byte pointers plus `(sizeof(RpMorphTarget) * n)` (columns), and
    `numMorphTargets` is updated first (688 before 691).
  - `bapipew`: `currentIndex` is the first loop's running index (`=0` in its location list), `triVert` is
    `faceIndex & 0xC0000000` then `>>= 30` (lines 378-381, columns).
  - `native`: `*outUV++` (169:15 is the `++`), `curUV->u`, and the mallocs' `sizeof` positions, which set a JumpThreading
    cost. `const int compressedSize = numVertices * sizeof(RwUInt32)`: a register in the DWARF, not 4.
  - `p2define`: `_NodeCreate` walks `outputs`; `RxLockedPipeUnlock`'s two `numNodes * numClusters` terms are separate
    statements, and `depChaseBlockSize`'s first assignment comes before `topSortBlockSize`.

**FAKEMATCH**

- `baintogl.cpp`, `_rwOpenGLRasterUnlock`: the three `data[...]` stores mix `y * nextWidth * 3 + x * 3` and
  `(y * nextWidth + x) * 3`; the columns (913:38, 914:42, 915:42) say they're spelled alike. (**Corrected** in
  `2026-11-05-0314-fakematch-2013-baintogl-texcreate-memoryheap.md`: they are, and the mix was protecting `srcPixel`.)
- `texcreate.cpp`, `ReadTextureDataRaster`: `curHeight - 1 == 0` in the break test. What's needed is a second term of two
  instructions before SROA, so the first SimplifyCFG doesn't fold the `&&`, the first InstCombine can't sink `curMip++`
  alone and `curData`'s add ends up after it. (**Corrected** in `2026-11-05-0314-fakematch-2013-baintogl-texcreate-memoryheap.md`: the test is plain, the halving is
  if/else.)

**Unconfirmed**

- `GetDataAsMips`' four offsets are a search result (one of the 12 of 75 mixes that give both builds' LSR choice);
  the columns only show the `+`.
- `(size_t)` in `_rwOpenGLRasterLock`, and the 32-bit cast in `RpGeometrySortByMaterial`'s `vertexMap` size: other
  spellings give the same code. `pixelAs8888`'s expression in `_rwImageSetFromRaster4444` (no location, gives the rows).
- `savedViewport`'s `{=0,=0,=0,=0}` in `OpenGLRasterRenderFunc`: ours has no location for it; no code depends on it.

**Learned**

- Symptom files: `arm64-cmp-zero-le-means-a-block-between.md`, `jump-threading-cost-from-a-size-spelling.md`,
  `arm64-loaded-order-against-mul-order-is-a-sign-extended-operand.md`, `arm64-separate-terms-share-a-multiply.md`,
  `arm64-sext-of-a-truncated-iv-is-a-running-counter.md`, `phi-order-keeps-a-zero-from-being-hoisted-over-a-guard.md`.
- `tools/idiff.py` on a Bcc/B pair with the sense flipped: machine block placement puts the likelier successor first when
  neither is the fallthrough, and an ISel-time fallthrough leaves the inverted sense. `!prof` by hand on the IR branch
  tells the two apart in a second.
- `tools/cc.sh -S -emit-llvm` output can't have instructions moved (numbered values); renaming every value but the
  arguments and the entry block to `%vN` makes the round trip work, and shows how far one instruction may move.

**Next** (left)

- `p2define` 26/28:
  - `RxPipelineInsertDebugNode`: `b.ls` / `b` against `b.hi` / `b` on the `after` index test, the second inlined
    `PipelineNode2Index`. `!{"branch_weights", 2000, 1}` towards the rest on that branch gives the original's bytes;
    moving the `after == NULL` arm after the test in the IR doesn't, and neither do `!after`, swapped arms, the
    callee's shapes or `&` in the source. Which heuristic or block gives that probability is open.
  - `_NodeClone`: `add w8, w0, #8` against ours' folded `#0x80`, the original's `lsl w9, w27, #4` and all-64-bit sum, then
    `node` in x19. A 32-bit `~` mask on the name and cluster terms gets the mask and the 0x78 last, but narrows the sum;
    all 120 term orders, one statement or the last split off, gave nothing better for both builds.
