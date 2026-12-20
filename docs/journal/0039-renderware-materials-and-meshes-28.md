# 2026-10-19: RenderWare materials and meshes (#28)

**Done**

- `RWMBR/SDK/world/bamateri.cpp` (18 functions), `bamatlst.cpp` (11) and `bamesh.cpp` (15, with the mobile index
  buffers through `emu_Arrays*`) build from source; the library is identical with 79 units from source.
- New headers: `src/plcore/baerr.h` (with RenderWare's `RWERROR` macro: the core plugin ID and `_rwerror`),
  `src/babintex.h`; `RwMalloc`/`RwFree`/`RwRealloc` macros in `balibtyp.h`, the stream helpers in `babinary.h`, the
  plugin stream functions in `batkreg.h`, the `emu_Arrays*` declarations in `gl2toes2/emuinternal.h`.

**Learned**

- Four more symptom rows (a duplicated tail with a store each, two returns against a select of shifts, block order
  and `cmp #-1`, nested type tests against switch formation).
- RenderWare's own idioms help: the material list searches are `while (j--)`, `RpMaterialCreate` sets its colour
  through a local `RwRGBA color` (in the DWARF), and `RpMaterialDestroy` clears the texture with
  `RpMaterialSetTexture(material, NULL)`. The material free list's block size is 256 here (RenderWare's default is
  smaller): `.data` showed it after `make`.

**Next**

- More unit chunks: `Control (10/27)` (#92: `pedpath.cpp`, `phones.cpp`), `Pipes (2/2)` (#64).
