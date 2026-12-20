# 2026-11-05: FAKEMATCH cleanup, wave 14 (#1962: the cast fits the columns)

**Done** (`make` and `make ARCH=arm64` identical; FAKEMATCH lines unchanged: one replaced by one closer to the
evidence)

- `AEAudioHardwarePC.cpp`, `CAEAudioHardware::RescaleChannelVolumes` (#1962): `SoundLengthMs = (Int16)(m_p...->
  GetLength());`, the parenthesised operand the columns asked for, followed by a dead read
  `(void)(SoundLengthMs > 0);` that stands for the original's statement on the empty lines 1100-1101. Both builds
  match, and the early `sxth w25` now carries the `(`'s column, one before `m_pPhysicalAudioChannels`, as in both
  originals (1099:27 against 1099:28). The FAKEMATCH tag stays on the dead read (its spelling is a guess).
- Same function, the location list the issue also noted: `fCompressedHardwareScalingFactor` has no initialiser and
  its value is one statement, `(3.0f - (fTotalUncompressableVolume * 0.8f)) * 16383.0f / fTotalCompressableVolume`.
  The original's list is only the clamp's `=16383f`; the initialiser added `=0`, and the two-statement form a
  register range for the intermediate value. `3.0f - (... * 0.8f)` also gives the original's rows (the constant 3 on
  the `-`'s column, the `vldr` of -0.8 on the `*`'s, 30 columns apart as in 1135:68/98); `3.0f + ... * -0.8f` puts
  both on the `*`'s. `dwcmp --loclists --scopes --inlined --types --frame` is now clean for the function on both
  builds.
- Not solved, nothing new worth a comment beyond what's below: #2034 (`TestMatrix`), #2009, #2023, #2025 (the
  undecidable notes stand). #811 and #735 weren't worked: `Automobile.cpp` and `Vehicle.cpp` are in open pull
  requests (#2139, #2145).

**Learned**

- **A cast's conversion takes its operand's column**, not the cast's: in `SoundLengthMs = (int)(Int16)x->Get();` the
  frontend gives the `(Int16)` truncation the column of `x` and the `(int)` sign extension the column of `(Int16)`.
  The instruction that survives InstCombine's `sext(trunc)` rewrite kept the truncation's column. So the original's
  1099:27 is the `(` of `(Int16)(m_p...)`, and the earlier waves' reading (the `)` of a cast) was off by that rule.
- **What the arm64 original needs is an early `sext i16 to i32`**: the divisor (`/ SoundLengthMs`, converted to float
  through an `int`) must reuse a sign extension made before the `GetPlayTime` call, or ours keeps the call result
  in a callee-saved register across the call and sign-extends after it (`idiff -m`: one `sxth` moves, then registers
  change all over the function). `-debug-only=early-cse` (arm64 debug clang) shows the dead read's `sext` taking the
  division's: `EarlyCSE CSE: %conv184 = sext i16 %conv169 to i32 to: %conv170 = sext ...`, the compare then deleted as
  trivially dead. The same mechanism as #731's `(void)(m_DummySlot != -1);`
  (`docs/symptoms/early-sign-extension-from-a-dead-int-read.md`).
- Two independent functions in the audio code now want a dead read right before a use that only an assertion-like
  statement explains (#731 before `IsSoundBankLoaded(bank, slot)`, #1962 before dividing by the length). The binary
  has `AssertFailed` only in gl2toes2's `ImplDebugging.cpp`, so the game's own assertion macro isn't visible;
  a release form that still evaluates its condition (`((void)(e))`-like) would fit both.
- #2034: an IR with `x` stored as an `i32 0` and `y`/`z` as one `store i64` (the arm64 shape) matches arm64 but not
  armv7 (524 bytes against 508), so the original's IR didn't merge y and z itself.

**Next**

- If the maintainer agrees on an assertion macro, #731 and #1962 (and `carctrl.cpp`'s
  `(void)(LanesToChooseFrom - 1)`) could share it; the conditions themselves stay guesses.

**Corrected (2026-11-06):** #1962's dead read and its assertion theory were wrong; the original has explicit `(float)`
casts. See `docs/journal/2026-11-06-0247-fakematch-1962-float-casts.md` and
`docs/symptoms/explicit-float-cast-of-a-narrow-int.md`, which replaces the symptom named above.
