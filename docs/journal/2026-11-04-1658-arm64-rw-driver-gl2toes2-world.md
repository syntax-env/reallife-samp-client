# 2026-11-04: arm64: RenderWare driver, gl2toes2 and world (#1736, #1737, #1738, #1741, #1742, #1754, #1755, #1757)

**Done**
- 40 more arm64 functions match in 15 units, with armv7 unchanged (`make` identical, every touched unit still
  matches whole on armv7): datblkcb, palquant, d3d8tex, DXTTextureSwizzler, xboxtex, ImplArrays, ImplSkinning,
  babinwor, baclump, bamatlst, bamesh and baworld now match whole and link from source on arm64 (their rows left
  `config/nonmatching-arm64.csv`, with ImplShaderCache, which links with #1943's tools). imrascnv went from 6/19 to
  14/19, texcreate from 6/10 to 8/10, baconvgl from 2/5 to 3/5. `make ARCH=arm64` identical.
- No header changes. The fixes are all in the units' own code:
  - **32-bit sizes** where ours had `sizeof` (arm64 shows `lsl w`/`mul w`): `width * height * 4` and `* 2` in the
    texture creators, `s * 8` in `dxtSwizzler_SwizzlePVR`, `indexCount * 2` in ImplArrays, a `RwUInt32 memSize` in
    `_rpMaterialListAlloc` (the DWARF's type), `sizeof(float) * 12 * numMatrices` in `emu_SkinSetMatrices` (one
    `smull` by 48; the `*` at 42:48), `depth / 8` in `_rwOpenGLNativeTextureReadD3D8`.
  - **Pointer-sized** terms the other way: `RpWorldPluginAttach` registers `sizeof` each module's globals struct (the
    DWARF has `rpMaterialGlobals`, `rpMeshGlobals`, `rpClumpGlobals`, `rpLightGlobals`; the geometry module's is a
    `RwFreeList *`, no type in the DWARF), `_rpMeshRead`'s per-mesh size is `sizeof(RpMesh) + ` a pointer (40 on
    arm64, 20 on armv7; which pointer type is unconfirmed), `_rwDataBlockMgrCreateBlock` rounds to a pointer's
    alignment and keeps a `size_t memSize` per block (the DWARF's locals).
  - `ReadTextureDataRaster` reads 20 bytes on both builds (`NativeTextureInfo` is 24 in memory on arm64, and
    `bantexgl.cpp` writes `sizeof`, 24): a literal 20, so the arm64 original reads what the PC files hold.
  - **Pointer walks**: loops that index with the counter (`p[x]`) get a 64-bit counter and compare on arm64; the
    original's compare is 32-bit beside a 64-bit address register, so it walked a pointer (new symptom
    `arm64-32-bit-loop-compare-shows-a-pointer-walk.md`). imrascnv's alpha scan, mipmap and 8888/888 converters,
    baconvgl's `OpenGLImageFindFormat`, datblkcb's `_rwDataBlockMgrRecallBlocks` (the DWARF's per-branch
    `dataBlockNum`/`offsets` locals).
  - **Order from the line tables** (store merges and load scheduling armv7 can't see): `RpWorldStreamRead`,
    `RpWorldCreate` (a chained `x = y = z = 0.0f` over three lines, `rwLinkListInitialize(&clumpList)` first, the
    sector's counts before its pointers), `_rpMeshRead`/`_rpMeshWrite`, `_rwPalQuantMatchImage`, `GetNumLevels`
    (`numLevels++` first, height shifted before width), the radius interpolation in
    `_rpAtomicResyncInterpolatedSphere` (end radius first: `(end - start) * scale + start`), `~ArrayState`
    (`curArray` declared before `lastArray`), `SetupVertexState` (`vertexStride * vertexCount`), `nativeRaster.width
    == raster->width` in the D3D8/D3D9 readers, `fpCallBack == NULL`.
  - `emu_ArraysVertexAttrib` calls `RQVertexBufferDescription::SetAttribute` (the DWARF's inlined call at 374).
  - `_rwPalQuantInit`: `splice[i] |= (i & j) ? mask : 0;` (the `if` form keeps a select in 32-bit lanes; this one
    becomes 64-bit shifts and masks as in the original).

**Learned**
- Two shapes matched without line-table support, both unconfirmed: `GetMipSize` returns
  `(dxtFormat == 1) ? (a * b) >> 1 : a * b` (line 70's columns, 7 and 17, suggest a macro), and the PalQuant
  ternary. Neither contradicts the line table; neither is FAKEMATCH.
- `_rpMeshRead`'s columns (the `*` at 73, `numMeshes` at 79) leave an 18-character `sizeof(...)`, which
  `sizeof(RwUInt32 *)` fits; `_rwDataBlockMgrCreateBlock`'s leave 8 characters for the rounding term (a macro?).

**Next**
- imrascnv: `_rwImageSetFromRaster565/1555/4444` (the four byte stores share line 515:13, a macro or one statement,
  with the channel values computed on 512/513 at column 25: `pixelAs8888 = ...`?), `_rwRGBAFromImage32` (28 bytes
  short), `_rwImageFindNearestPaletteColor` (walking `palette` didn't do it).
- texcreate: `GetDataAsMips` (register/ordering in the mip loop), `ReadTextureDataRaster` (where `curMip++` is
  scheduled; the line table has `curData += 2 * ...`-like columns at 538:28, which didn't change it).
- baconvgl: `_rwOpenGLRasterSetImage` (the inlined palettised path's two `!=` tests on lines 665/666 and a
  `height * width` memcpy size), `_rwOpenGLImageSetRaster`.
- bageomet (numVertices sign-extended once at 2473:23 in `GeometryStreamGetSizeActual`), baworobj's two Sync
  functions, baintogl, basprigl, barstate's `_rwOpenGLSetRenderState`, bapipew, native, EmuMatrices (inlines from
  `RQMatrix.h`, the RenderWare-core agent's header).
