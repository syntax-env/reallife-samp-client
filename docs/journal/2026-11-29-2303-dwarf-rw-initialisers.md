# 2026-11-30: DWARF initialisers in p2core, baworld and rtanim

**Done.** I put back the original's initialisers in `RxClusterGetAttributes` and
`RxPipelineClusterGetCreationAttributes` (`result = -1`, so the `else` goes away), `RpWorldPluginAttach`
(`state = 0`), `RtAnimInterpolatorAddAnimTime`/`SubAnimTime` (`triggered = FALSE`) and
`RtAnimInterpolatorAddSubInterpolator` (`outOffset = 0`, with the test flipped). The bytes are unchanged on both
architectures.

**Learned.** When a location list starts with a constant the code never uses (`=0 r11`, `=0xffffffff r0`), the
source has an initialiser at the declaration that is overwritten before it's read. `SubAnimTime`'s `triggered` is
`const 0` in the original, so the value assigned to it later has no location at all.
