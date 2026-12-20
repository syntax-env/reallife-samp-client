# 2026-11-30: #2815 final sweep: Audio's volume, roll-off and timing constants

**Done** (the Audio leftovers the earlier #2815 agents reported; all names ours, `cuenums` has no originals for
them):

- `AEBasicDefinitions.h`: `AE_NO_POSITION` (-1000.0f), each coordinate of the "no position" vector that
  AEScriptAudioEntity, AEDoorAudioEntity and AudioEngineInit_overlay set and compare against (a sound with it is
  played in the frontend).
- AudioEngine.cpp: `AE_MASTER_VOLUME_STEPS` (64.0f, the menu's master volumes scale by `1.0f / 64.0f`) and
  `AE_LOADING_TUNE_FADE_IN_STEP` (0.005f).
- AEScriptAudioEntity.cpp: the gym loops' envelope phases (`AE_MISSION_ENVELOPE_FADE_IN`/`_FADE_OUT`, 1.0f/2.0f)
  and their 18 dB fade (`AE_GYM_LOOP_FADE_DB`).
- AEPedAudioEntity.cpp: `AE_PED_FREQUENCY_VARIANCE` (0.0588f, six uses) and `AE_PED_SWIM_WAKE_VOLUME_OFFSET`
  (-20.0f, two).
- AEWeaponAudioEntity.cpp: the two roll-off factors (`AE_WEAPON_ROLLOFF` 0.66f, `AE_WEAPON_LOUD_ROLLOFF` 1.25f) and
  the two frequency ratios that are musical intervals, 2^(-4/12) and 2^(3/12) (`AE_FREQ_RATIO_DOWN_4_SEMITONES`,
  `AE_FREQ_RATIO_UP_3_SEMITONES`).
- AEPedSpeechAudioEntity.cpp: `AE_PED_SPEECH_RANGE_SQR` (1600.0f, three uses).

**Left as numbers on purpose:** the per-case volume offsets and frequency scalings assigned to named locals
(`fSwingVolumeOffset = -6.0f`, `fAttackedVolumeOffset = -9.0f`, ...): the local says what they are and each value is
a tuning choice. The one-off stat thresholds in AEPedSpeechAudioEntity (650, 10000, 600, 200), the 0.7071f
equal-power mix in PlayGunSounds (its formula shows it), the fade steps (0.1f, 0.01f) and the mission slot count
4 (the array's size).

**Checks:** `make` and `make ARCH=arm64` identical; `tools/cuenums.py --brief` over the changed objects gains no
"only in ours" (AudioEngine's and AudioEngineInit_overlay's one "only in the original" each, `AssocGroupId` and
`ScriptSlotAudioEvents`, were there before); `tools/format.sh --check` clean.
