# 2026-10-30: Code/Audio 8/10, AEStaticChannel_PC from source (#40)

## Done

- `CAEStaticChannel::SetAudioData` matches, so `AEStaticChannel_PC.cpp` moved from `wip/` to `src/` (15/15
  functions, nothing taken from the original). `make` is identical. No FAKEMATCH.
- `AESoundManager.cpp` (still `wip/`) is up from 49/52 to 51/52: `CAESound::GetSlowMoFrequencyScalingFactor` and
  `CAESoundManager::Service` match. `CAESoundManager::RequestNewSound` (236 against 232) is left.
- `AEStreamingChannel.cpp` (still `wip/`, 26/27): no new match. Its `IsBadSample` lost the `high` local the DWARF
  doesn't have (same code), and its first comment records what the original's IR must have looked like.
- The chunk stays open: two units are left in `wip/`.

## Learned

- `SetAudioData`'s reloads of `this`'s fields after each `memcpy` came from the destination being written as
  integer arithmetic, `(void *)((UInt32)buf + offset)`: the `inttoptr` hides the `malloc` result from alias
  analysis. The rest followed the line table: the zero-loop-start case (lines 227-232) comes before the loop case
  (243-262), so the source is `if (!m_dwLoopStart) { ... } else { ... }` (column 5 of line 224 is the `!` of
  `if(!m_dwLoopStart)`), and the guard is `if (!numBytes || !SampleRate)`, which if-converts where `== 0` doesn't.
  Symptoms: `docs/symptoms/memcpy-reloads-fields-integer-pointer-arithmetic.md`,
  `docs/symptoms/not-operand-or-guard-if-converted.md`.
- The non-const file-scope constant lead from #35 matched again: the compile unit lists
  `_ZL30AE_SLOW_MO_FREQ_SCALING_FACTOR` (plain `float`, line 21). With it, `GetSlowMoFrequencyScalingFactor` needed
  early returns; the DWARF has no local for the factor. Added to `docs/symptoms/non-const-file-scope-constants.md`.
- `CalculateVolume`'s locals are declared at lines 727-729, before the `if` at 732, and the DWARF has one inlined
  `GetHeadroom`: the subtraction is one `m_ListenerVolume -= GetHeadroom();` after the `if`/`else`. With the locals
  declared inside the `else`, the out-of-line copy matched but the copy inlined into `Service` didn't sink the
  shared tail. Symptom: `docs/symptoms/sunk-common-tail-needs-function-scope-locals.md`.
- `NewVPSLentry`'s setters in the order InUse, PhysicallyPlaying, RequestedStopped, AudioHardwareAware keep its
  out-of-line copy matching and fix the store order of the copy inlined into `RequestNewSound` (tried all 24
  orders; 6 keep the out-of-line copy).
- `Service`'s frame-delay loop: the line table's column 62 on line 1484 put the subtraction inside the call
  (`SetFrameDelay(nFrameDelay - 1)`, `adds #0xff`), and the `ldrb`/`sxtb` pair came from reading the delay after
  `SetAudioHardwareAware(TRUE)`. Symptom: `docs/symptoms/byte-loaded-sign-extending-instead-of-sxtb.md`.
- `RequestNewSound`: replacing our return phi by a `ret` in the found block of the IR matches (backend-only and
  through -O2), and the original's `mov r0, r8` carries the return statement's line (1535) where ours carries the
  closing brace. So the original's IR had two `ret`s; clang 5 gives one return block for two `return`s and the
  -O2 pipeline doesn't duplicate it, so which source shape does it is open.
- `FillBuffer`: adding `or (icmp ugt hi, 0xf800), (icmp ult hi, 0x800)` to our -O2 IR in place of the range check
  and compiling backend-only gives the original's two branches and size (456). InstCombine only folds an `or` of
  two compares of the same value, so the original's two compares were on values only the backend merged.
- Round-tripping `AESoundManager.cpp`'s IR through `tools/cc.sh --c f.ll` doesn't reproduce `Service` (or `Reset`)
  even unedited, so IR experiments there aren't reliable; for `RequestNewSound` and `FillBuffer` they are.

## Next

- `RequestNewSound`: find the source shape that gives a `ret` in the found block.
- `FillBuffer`: find two compares that InstCombine won't fold but the backend merges; then the second loop's
  low-byte test polarity and the memclr/memmove address operand order.
