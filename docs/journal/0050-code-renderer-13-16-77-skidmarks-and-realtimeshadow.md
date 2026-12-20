# 2026-10-20: Code/Renderer (13/16) (#77), skidmarks and RealTimeShadow

**Done**

- `Code/Renderer/skidmarks.cpp` (9 functions) and `RealTimeShadow.cpp` (51: the shadow cameras, the real-time shadows
  and their manager) build from source; the library is identical with 106 units from source.
- One FAKEMATCH: `CRealTimeShadow::Update`'s type test, written as two branches with the same body (cleanup issue #252).
- Headers:
  - `CRGBA::operator=` is now inline in `color.h`, as the DWARF says. It changed none of its 23 users' matches.
  - `Renderer/RealTimeShadow.h` comes from the reference. New partial `RwStuff/VisibilityPlugins.h`,
    `Pipes/CustomBuildingRenderer.h` and `Pipes/MBR/CustomBuildingDNPipeline.h` (the day/night balance inlines), and
    RenderWare's `baimras.h`.
  - Added `CShadows::StoreRealTimeShadow`, `CTaskSimpleJetPack` (the whole class; 6/6 vtables match), and handy.cpp's
    `_BUGFIX` Im2D wrappers and `RpClumpGetBoundingSphere`.
  - RenderWare macros: Im2D vertex setters; the camera's raster, frame and current camera; frame matrix; light frame;
    geometry flags; atomic flags, render callback and bounding sphere; texture filter and addressing; raster size.
- `docs/workflow.md`: PR titles start with the issue number (user decision).

**Learned**

- Five symptom rows (`docs/decompiling.md`): how a global is read (accessor or field) changes what gets hoisted; a
  second element indexed directly; inline operators; two compares against a range check; a `bool` value against a
  threaded jump.
- RenderWare's texture filter and addressing macros are read-modify-writes of a 32-bit field. LLVM narrows them to
  byte stores (`strb` at +0x50 and +0x51), which is what the original has.
- Counting funcdiff's `!` lines is a poor guide once a function's size changes: everything after the change shifts.
  An edit distance over the instructions with the registers normalised (a scratch script, not in the repo yet) showed
  what was left much faster. Worth adding to `tools/`.

**Next**

- The next unclaimed chunks, smallest first (#190, #31); `Shop_FurnishAisles` (#142).
