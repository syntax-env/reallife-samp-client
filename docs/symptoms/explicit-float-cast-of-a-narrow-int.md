# An explicit (float) cast of a narrow int

Family: 4.7

**Symptom:** an `Int16`/`Int8` local read as a float: the original sign-extends right after the assignment, before a
later call, on the row of the assignment's truncation, while ours sign-extends next to the use and keeps the call
result live in a callee-saved register across that call (arm64 shows it in the bytes; armv7 can match with only the
row wrong). A dead read of the local as an `int` gives the bytes, but on armv7 the row is the dead read's, not the
truncation's: compare rows, not only bytes.

**Try:** an explicit `(float)x`. An implicit conversion promotes first (`sext i16 to i32`, then `sitofp`), and
InstCombine folds that `sext` of the `trunc` into shifts at the use. The explicit cast is a direct `sitofp i16`, which
keeps the `trunc`; code generation legalises it into a `sign_extend_inreg` with the truncation's row and order. The
columns show the cast: the conversion takes its operand's column, so a continuation line whose conversion sits 7
columns past the indentation has a `(float)` there. `CAEAudioHardware::RescaleChannelVolumes` (#1962): `... *
(float)(SoundLengthMs - ...->GetPlayTime()) / (float)SoundLengthMs` (rows 1103:12 and 1104:12, a `(float)` from column
5). This replaced a `(void)(SoundLengthMs > 0);`, which only worked by making InstCombine visit a `sext` before the
later read's, while the `trunc` had two uses.
