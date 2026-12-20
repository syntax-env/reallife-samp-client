# 2026-11-29: DWARF pass over ten RenderWare and render-queue units

**Done.** I fixed locals and scopes against the original's DWARF in `RenderQueue`, `ImplShader`, `ImplArrays`,
`RQES2Texture`, `wrldpipe`, `RQES2State`, `stdkey_hanim`, `palquant`, `native` and `imrascnv`. The bytes are unchanged
on both architectures.

**Learned.**
- When a function's whole body is in one lexical block, the original has `if (flag) { ... } return x;` instead of an
  early return for the opposite case. Examples are `_rpGeometryNativeSize`/`Write` and `RQ_Command_rqTargetScissor`.
  Flipping the test changes no bytes.
- `_rpGeometryNativeCompressNormal` tests `val >= 0.0f` and puts the positive case first. The order of the two
  `newVal` blocks in the DWARF shows this, and with `-ffinite-math-only` the code comes out the same.
- A local that holds a tail call's result (`result = _rpOpenGLLightPluginAttach(); return result;`) keeps only its
  initialiser's `const 0` location, which is what the original's `_rxWorldDevicePluginAttach` has.

**Not done.**
- `RenderQueue::ProcessCommand` has a block with no code holding `tcommand`/`tflags`/`tcmd` (lines 168-171). It looks
  like dead debug code, and putting it back would mean inventing what it did.
- `texcreate`'s `compressedFormat` is a `GLenum`. That unit doesn't include the GL headers, so the local wasn't added.
