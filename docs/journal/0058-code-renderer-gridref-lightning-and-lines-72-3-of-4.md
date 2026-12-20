# 2026-10-20: Code/Renderer gridref, lightning and Lines (#72, 3 of 4)

**Done**

- `Code/Renderer/gridref.cpp` (5 functions), `lightning.cpp` (no code) and `Lines.cpp` (3 functions) build from
  source. 120 units now build from source. `glass.cpp` is the rest of #72.
- `RwIm3DVertexSetRGBA` (`baim3d.h`) now converts each channel through `RwUInt32` before its byte. Its four users
  (`fluff`, `skidmarks`, `birds`, `Lines`) all match with it.

**Learned**

- `CLines::RenderLineWithClipping` passes float colour channels to `RwIm3DVertexSetRGBA`, and the original masks each
  converted channel (`uxtb`, `uxtb16`, `uxth`). A float converted straight to a byte isn't masked; a float converted
  to `RwUInt32` and then truncated is.
- `ImmediateLine2D` sets both vertices' positions, then both colours. `tools/permuter.py` found the order.

**Next**

- `Code/Renderer/glass.cpp` (#72).
