# 2026-11-30: RwIm3DSetTransformPipeline's no-code read as an empty test (#484)

**Done:** the NULL arm's FAKEMATCH `(void)(pipeline != RWIM3DGLOBAL(im3DTransformPipeline));` is now an empty
`if (pipeline != RWIM3DGLOBAL(im3DTransformPipeline)) { }`. Both builds stay identical; `cuenums --brief` is 0/0/0 and
`dwcmp` reports the function OK on both targets.

**Decided (maintainer):** the read's spelling can't be read from either binary, so this is the maintainer's choice.
The empty test was picked because it fills the NULL arm's three code-less lines (1003-1005) before the split store
(1006-1007). The comment marks it unconfirmed.

**Learned (ruled out again this session, on both targets):** the natural forms all give armv7 76 bytes against 64 and
arm64 a difference at +0x18: `X = pipeline != NULL ? pipeline : P` and three other ternaries, ternaries of
assignments, the plain if/else in either arm order, and `if (pipeline == NULL) pipeline = P; X = pipeline;`. The
DWARF has no local besides the parameter, so no copy of `pipeline` either. The PC executable's
`RwIm3DSetTransformPipeline` (`0x7efac0`) keeps no read; MSVC drops one anyway.
