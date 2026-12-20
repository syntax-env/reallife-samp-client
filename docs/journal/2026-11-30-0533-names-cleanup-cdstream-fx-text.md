# 2026-11-30: #2815 cleanup: the CD stream's constants in one header, MS_Shadows, fx scales, GXT, script arrays

**Done** (the cross-directory part of #2815):

- **CD stream:** the image sector size (2048) was defined three times under three names: `CDSTREAM_SECTOR_SIZE`
  (eecdstream_osw.cpp), `STREAMING_SECTOR_SIZE` (streaming.cpp, #2857, and FileLoader_overlay.cpp, #2853) and
  `CUTSCENE_DIR_SECTOR_SIZE` (CutsceneMgr_overlay.cpp, the cutscene archive's directory, same unit). They are now
  one `CDSTREAM_SECTOR_SIZE` in a new `Code/IOP/cdstream/cdstream.h` (macros only; its name is ours, the DWARF
  declares the CdStream functions in no header), which eecdstream_osw.cpp and `Renderer/Streaming.h` include.
  eecdstream_osw.cpp's other `CDSTREAM_*` names (the position's image shift and sector mask, the status codes)
  moved there too: streaming.cpp had its own copies of two status codes and spelled the shift and mask as `24`
  and `0xffffff` (FileLoader_overlay.cpp's `<< 24` too).
- `MS_SHADOWS_*` (MobileSettings.h, #2831) in Main.cpp, Core's Renderer.cpp and Ped.cpp's `MS_Shadows` tests (Ped's
  comment that quotes the original's line and columns keeps the number).
- `FX_SYSTEM_CULL_DIST_SCALE` in `Effects/fxSystem.h` and `FX_EMITTER_LOD_SCALE` in `Effects/fxEmitter.h`, used
  where fxSystem.cpp and fxEmitter.cpp divide by them.
- `GXT_ERROR_STRING_SIZE` in `Text/text.h`, also as `GxtErrorString`'s dimension.
- savegame_overlay.cpp's `CTheScripts::Save`/`Load` loops over the script arrays use script.h's sizes (#2837):
  17 bounds.

**Learned / observation:** `EmuImmRendering.cpp`'s `32677.0f` may be an original typo for 32767; left as written
(it matches), worth a look in the intent pass.

**Checks:** `make` and `make ARCH=arm64` identical; `tools/cuenums.py --brief` over the changed objects shows no
"only in ours"; `tools/format.sh --check` clean.
