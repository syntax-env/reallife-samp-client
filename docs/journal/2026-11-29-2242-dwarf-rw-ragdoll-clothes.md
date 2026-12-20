# 2026-11-29: DWARF pass over ten RenderWare, Ragdoll and Clothes units

**Done.** I fixed locals and scopes against the original's DWARF in `EmuRenderTarget`, `IKChain`, `basector`,
`baimage`, `clothes`, `OctTree`, `BoneNode`, `openglpipe`, `cpuext` and `bamesh`. The bytes are unchanged on both
architectures.

**Learned.**
- RenderWare's plugin wrappers return through a local (`plug`, `offset`), and so do `_rwCPUHave*` (`result`).
  `tools/dwcmp.py` lists these as `missing:` locals.
- When a local the original has no location for is listed at function scope although it was declared deeper, it can
  be clang dropping the lexical block of a variable that has no location. Examples: `MoveBonesToTarget`'s
  `testClampStuff` and `_rxOpenGLDefaultAllInOneRenderCB`'s `i`. Moving the declaration doesn't help, so these are
  left.
- `_rpMeshSize`'s `size` local (declared on line 828) can't be put back: writing `size = ...; return size;` merges
  the two shifts into a select, and the original doesn't.

**Unconfirmed.** `_rxOpenGLAllInOnePipelineInit`/`Term` loop `texUnit` from 0 to 1, which is the DWARF's
`texUnit` location (0, then 1). The loop's real bound is unknown and is written as `1`.
