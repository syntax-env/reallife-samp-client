# 2026-10-30: basprigl.cpp from source, chunk #9 closed

A closer pass on `RWMBR/SDK/driver/mbr/basprigl.cpp`, the last unit of #9 (4 of 8 functions matched in `wip/`).
All 8 match now, and the unit builds from `src/` with `make` identical.

## Done

- `_rwOpenGLRasterClearRect` (836 against 856 bytes): the line table shows `rasterData += rect.y * stride;`
  (line 735) before a `switch` on the pixel format (line 738 holds both the 888 and the 8888 compare), loops that
  index `rasterData[x * 3 + n]` and advance `rasterData += stride` once per row (lines 750 and 764), and a
  `default:` that unlocks and returns `FALSE` (line 768). The draft had an `if`/`else if` chain indexing
  `(rect.y + y) * stride` in every store.
- `OpenGLRasterRenderAsTexturedQuad` (inlined into `OpenGLRasterRenderFunc`): its abstract DIE (not the inlined
  copy, so `tools/locals.py` misses it) has a `rasExt` local (line 388); `rasExt = RASTEREXTFROMRASTER(...)` at
  line 438, before `emu_glEnable` at 439, puts the `RasterExtOffset` load before the call. The locals are `GLfloat`,
  declared on lines 384-394 in the order now in the source. `blitx` is `x / W * 2.0f - 1.0f` on one line (417);
  `blity` is `-(y / H * 2.0f - 1.0f)` (the `vneg` carries line 418), so the vertices pass `blity` and
  `blity + blith`. That took the function from ratio 0.80 to 0.90 (same 1216 bytes).
- `OpenGLRasterRenderFunc` (1216 against 1212): the rest was which argument got a callee-saved register; writing the
  inner switch's `rwRASTERTYPECAMERA` case first fixed it (symptom `case-order-decides-which-argument-is-spilled.md`).
  `_rwOpenGLRasterRender` and `_rwOpenGLRasterRenderFast`, which only differed in their tail-call offset, match with
  it.

## Learned

- A 4-byte register-allocation difference with identical blocks can come from case order alone. Cheap to try
  before IR experiments.

## Next

- Nothing left in #9.
