# 2026-11-06: FAKEMATCH cleanup #1962: the early sign extension is an explicit (float) cast

## Done

- `CAEAudioHardware::RescaleChannelVolumes`: the dead `(void)(SoundLengthMs > 0);` is gone. The statement reads
  `... * (float)(SoundLengthMs - ...->GetPlayTime()) / (float)SoundLengthMs`. Both builds match; rows (boundaries,
  line-0 rows, row-to-row mapping), location and block ranges and `dwcmp --loclists --inlined --scopes --types --frame`
  agree with the originals over the statement.
- Replaced `docs/symptoms/early-sign-extension-from-a-dead-int-read.md` (wrong diagnosis) with
  `docs/symptoms/explicit-float-cast-of-a-narrow-int.md`.

## Learned

- There was no int read to find. The final IR behind the dead read wasn't a kept `sext i32`: it was `sitofp i16` of
  the `trunc` on arm64. The dead `sext`, visited first, reached the `sitofp` before InstCombine could fold it, and
  `sitofp(sext)` became `sitofp i16`. An explicit `(float)` gives that directly.
- The tell was on armv7, whose bytes matched all along: our `sxth` had the dead read's row, the original's the
  truncation's (1099:27), which a `sitofp i16` legalised at code generation carries. Bytes matching isn't enough
  on the architecture that "already works": compare its rows too.
- The rows: the conversions are at 1103:12 and 1104:12. A cast's conversion takes its operand's column, so `(float)`
  runs from column 5 on both lines (4 tabs). The numerator's cast is that column evidence only; the bytes don't need it.
- The original writes `if(`, no space: compares at 1094:11, 1106:7 and 1108:12 are the condition's first column.

## Next

- Unexplained, no code effect: `m_fLinearChannelVolumeList` at 1102:32, one column past a plain ` = `, and rows 1013:6
  and 1013:7 (and arm64's 1023:8 and 1023:72) that are one row in ours.
- #731's dead read has the same shape; check its rows on the architecture that matches without it.
