# A `!` in the condition's columns shows which arm the source wrote first

Family: 4.2

**Symptom:** on arm64 a function a few instructions shorter than the original with a long `if`/`else` (`CPostEffects::
HeatHazeFX`: the debug-mask quad and the heat-particle loop), the GOT address of a global used in both arms
(`pRasterFrontBuffer`) kept in a register in one part and reloaded in the other, the other way round in the original.
The original's line numbers put the `else` arm's statements before the `then` arm's (the loop at 4736-4868, the
quad at 4879-4920), and the condition's row has two columns one apart (`4732:6` and `4732:7`).

**Try:** the arms the other way round with the test negated (`if (!m_bHeatHazeMaskModeTest) { loop } else { quad }`):
the extra column is the `!`. The IR is the same up to the order of the blocks, which steers the register allocator's
split and spill choices. armv7 matched both ways.
