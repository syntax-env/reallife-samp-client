# 2026-11-06: Audio's sound IDs by name from the per-bank enums (wave 19)

**Done**

- #2264 (#1506) added `src/Code/Audio/PC/Sounds.h`: the 60 per-bank sound-ID enums the DWARF has, each with its
  original line. It also added the DWARF's `AE_VAT_*` vehicle audio types to `AEBasicDefinitions.h`, and named every
  sound in AEPoliceScannerAudioEntity and AEScriptAudioEntity.
- #2277 (#1509) did the same for AEWeaponAudioEntity, AEWeatherAudioEntity and AudioEngine.
- This PR (part of #1503) does it for AEFrontendAudioEntity and AEGlobalWeaponAudioEntity.

**Learned**

- **A unit's per-bank enums say which bank each literal sound ID is from.** cuenums lists the `Sounds.h` enums
  the original's unit uses, so after naming, the unit's list must equal the original's:
  - a bank picked wrongly shows up as "only in ours";
  - a bank the original left as numbers (AEScriptAudioEntity's heavy gate) has no enum in the list.
- **For mission banks, the event's name gives the bank** (`SOUND_DUAL_*` is SCRIPT_DUALITY, `SOUND_FREEZER_*` is
  SCRIPT_MEAT_BUSINESS). Two cases stay numbers:
  - two banks share a value and a meaning, as with the blast door loop, sound 0 in both SCRIPT_BLACK_PROJECT and
    SCRIPT_UNCLE_SAM;
  - a test before the play picks the bank, as with `IsSoundBankLoaded(SND_BANK_SCRIPT_KEYPAD, ...)`: that test
    decides which bank's name each branch gets.
- **`!CGame::currArea` and `CGame::currArea == AREA_MAIN_MAP` don't always compile the same.** In
  `CAEWeatherAudioEntity::Service`, the `==` form inside the rain test changed how the `&&` chain before it was
  merged: 2 instructions more, a `cmp`/`it eq`/`cmpeq` where the original has `cbnz`. Elsewhere in the same unit
  both forms give the original's bytes. So naming an enum in a `!x` test needs a byte check like any other edit.
- `static const float X = ...;` tweak values in a function show in dwcmp `--types` as `const float` where the
  original has `float` (AEGlobalWeaponAudioEntity). Plain `static float` gives the same bytes and the original's
  type with its `DW_AT_const_value`.
- `CAESoundManager::AreSoundsPlayingInBankSlot` returns the DWARF's `AE_SOUND_NOT_PLAYING` /
  `AE_SOUND_VIRTUALLY_PLAYING` / `AE_SOUND_PHYSICALLY_PLAYING` (AESoundManager.h:50): 0, 1 when only virtually
  playing, 2 when one plays physically. Units that list that enum compare its result with
  `AE_SOUND_NOT_PLAYING` somewhere.

**Next**

- Add the `AE_SOUND_*` enum to `AESoundManager.h` once zyqvolt's #2190 (which changes that header) merges. Then use
  it in AEScriptAudioEntity and AEFrontendAudioEntity, where the original compares
  `AreSoundsPlayingInBankSlot` with it.
- AEPedAudioEntity (#1503): 13 sound enums, plus `SURFACE_TYPE_*` and the `AE_CAR..` vehicle audio types, are left
  to name.
- #1502, #1504, #1505, #1507: the same per-bank naming. The cuenums lists show which banks each unit uses.
