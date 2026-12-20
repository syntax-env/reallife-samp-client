# #41: AEWeatherAudioEntity::UpdateParameters matches

## Done
- `CAEWeatherAudioEntity::UpdateParameters` matches (the draft is 4/5; `AddAudioEvent` is left). The compile unit's
  DWARF lists non-const `float` statics with no location (`AE_WIND_MIN_VOLUME`, `AE_WIND_VOLUME_STEP_UP_SIZE`,
  `AE_WIND_VOLUME_STEP_DOWN_SIZE`, `AE_WIND_MAX_VOLUME`, `AE_WIND_MAX_FREQ`, `AE_WIND_FREQ_STEP_UP_SIZE`,
  `AE_WIND_FREQ_STEP_DOWN_SIZE`, `AE_SWITCH_PROBABILITY`), in first-use order, which gives their values (-33, 0.6,
  0.6, 21, 1.2, 0.1, 0.1, 0.07). With them in the wind code and the frequency step written as
  `if (sfOldFreqLeft < sfWindFreq) sfOldFreqLeft = MIN(sfOldFreqLeft + AE_WIND_FREQ_STEP_UP_SIZE, sfWindFreq); else if
  (sfOldFreqLeft > sfWindFreq) sfOldFreqLeft = MAX(sfOldFreqLeft - AE_WIND_FREQ_STEP_DOWN_SIZE, 1.0f);
  pSound->SetRelativeFrequency(sfOldFreqLeft);`, the line-408 MAX stays a branch (`vcmpe; it gt; vorrgt`) as in the
  original. The statics alone, with the old `fWindFreq` arms, still give `vmax`.

## Learned
- Same mechanism as #33's boom mike clamp (`docs/symptoms/clamp-macro-selects-from-non-const-statics.md`, in that
  pull request): the statics' loads keep the first SimplifyCFG from folding the MIN/MAX diamonds; GlobalOpt folds
  them later.
- `AddAudioEvent`: `0.4f * gfThunderFrequencyVariations[...] * 0.8909f` and `MIN(fEventVolume, 0.0f)` (the line
  table's forms) don't change its allocation; computing fEventVolume just before the third Initialise is 20 bytes
  shorter. Its constants have no statics in the DWARF.

## Next
- AddAudioEvent's register allocation (r8 holds 1 then 2 in the original, -100.0 in ours).
