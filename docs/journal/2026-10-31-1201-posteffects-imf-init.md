# 2026-10-31: PostEffects' ImmediateModeFilterStuffInitialize matches (#73)

**Done:** `CPostEffects::ImmediateModeFilterStuffInitialize` matches (`wip/Code/Renderer/PostEffects.cpp`: 35 of 45).
The original loads the camera raster's width and height before the first `logf`. In IR, moving the height's load
above the first call matched (`-disable-llvm-passes`), so the source read both sizes before the calls. The
DWARF's `iScreenSizeX`/`iScreenSizeY` (`Int32`, no location, declared at 1415-1416) are those reads:
`iScreenSizeX = RwRasterGetWidth(pRaster); iScreenSizeY = RwRasterGetHeight(pRaster);` then
`logWidth = (RwUInt32)(log((float)iScreenSizeX) / log(2.0f));`. The loads fold into `vldr`s and take the `log`
lines (1749:39, 1750:39), as in the original. `fScreenSizeX`/`Y` (`(RwReal)ms_imf.sizeDrawBufferX`, line 1413) now
feed the triangle's `2.0f * fScreenSizeX`, and `logWidth, logHeight`, `w`, `h` are declared before they're assigned,
as their DWARF lines say. `tools/dwcmp.py` agrees.

**Learned:** the guessed quad U/V stores (two lines without code per vertex) are still needed: without them the
function differs, though their values stay unknown (`DrawQuadSetDefaultUVs` overwrites them).

**Next:** Render, MobileRender and Radiosity; the remaining tail-call offsets follow their sizes (first comment).
