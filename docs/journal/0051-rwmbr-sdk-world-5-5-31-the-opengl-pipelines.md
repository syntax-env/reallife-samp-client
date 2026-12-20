# 2026-10-20: RWMBR/SDK/world (5/5) (#31), the OpenGL pipelines

**Done**

- Four of the chunk's five units build from source: `wrldpipe.cpp` (7 functions), `opengllights.cpp` (16),
  `nodeOpenGLWorldSectorAllInOne.cpp` (5) and `nodeOpenGLAtomicAllInOne.cpp` (7). The library is identical with 110
  units from source.
- `openglpipe.cpp` is in `wip/`: 19 of 20 functions match. `_rxOpenGLInstance` is 76 bytes too big. The code is the
  same, but the original keeps `instanceCB` and `meshHeader` in callee-saved registers and ours spills more. None of
  the shapes tried changes it: the loop counter's type, the order of the field stores, the callback test. Being
  bigger, it can't go in `config/nonmatching.csv` either, so #31 stays open for it.
- One FAKEMATCH: the texture coordinate lock test in `_rxOpenGLAllInOneAtomicInstanceVertexArray` is a bitwise `|`
  (cleanup issue #254).
- Headers:
  - New `opengllights.h`, `openglpipe.h`, `wrldpipe.h` and the two node headers.
  - New pipeline headers: `bapipe.h`, `p2define.h`, `p2renderstate.h`, `p2stdcls.h`, `bapipew.h` and the driver's
    `barstate.h`.
  - The emulator's array, lighting, material and matrix calls in `emuinternal.h`, and the OpenGL constants they take
    in `stubbedgl.h`.
  - RenderWare macros: link lists (first, terminator, next, data, add, remove), object sub-type and flag tests, light
    type, world flags, sector atomic type, node parameter data, resource use (`RwResourcesUseResEntry`), mesh prim
    type, matrix flag test, geometry morph targets and texture coordinate sets.
- `docs/workflow.md`: the repository only allows squash merges now. Stacked PRs need a rebase onto `main` after the one
  below is merged.

**Learned**

- Six symptom rows (`docs/decompiling.md`):
  - the order of an `||` decides whether a 16-bit flag test stays 16-bit;
  - testing the other operand first stops a second `if` on the same flag from being threaded away;
  - select arms;
  - masking each product of a packed colour;
  - `.bss` order follows the first reference to each static;
  - element-wise copies against `memcpy`.
- LLVM shrinks a static that only ever holds 0 and one other constant into a `bool`: `openglLightsMaxLights` is a
  `RwUInt32` set to 8, but the binary keeps one byte and selects 8 with `movne r, #8`. Write the `RwUInt32` the DWARF
  has.
- The original has a bug: the world sector instancer declares the prelit colours as `GL_FLOAT` (the atomic one uses
  `GL_UNSIGNED_BYTE`). Reproduced as is.

**Next**

- The next unclaimed chunks (#190 and on); `_rxOpenGLInstance` (#31) and `Shop_FurnishAisles` (#142).
