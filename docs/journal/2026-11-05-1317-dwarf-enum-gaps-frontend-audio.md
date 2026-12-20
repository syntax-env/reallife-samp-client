# 2026-11-05: FrontEnd and Audio names from each unit's DWARF enum gaps (wave 14)

**Done**

- #2156: FrontEnd MobileMenu, TouchInterface and chunk 7/17. This PR: Audio's AudioEngineInit_overlay, AESoundManager,
  AEStreamingChannel and AEAudioEnvironment: sound banks and slots, `SPEECH_SLOT_*` (AEPedSpeechAudioEntity.h:39),
  `eAudioEngineSurfaceTypes` (new `Audio/AudioCollisionTypes.h`), `CONTEXT_GLOBAL_END`, the audio zones' `AZ_*`
  (audiozones.h:100), and macros in place of two enums the original doesn't have.

**Learned**

- **The original's enum and constant gaps:** for each compile unit, list the enum types (named, or anonymous by
  their first enumerator) and the file-scope constants (`DW_TAG_variable` with `DW_AT_const_value`) in the original's
  CU, and diff them against our object's DWARF. "Only in the original" is a literal the original spelled by name.
  "Only in ours" is a name the original didn't use there, usually a name we invented as an enum. One
  `llvm-dwarfdump --debug-info` pass over the library (5 s, awk on `DW_TAG_compile_unit`'s name) gives every CU's
  list. It found `ProfileDataCount`, `menuFadeSpeed`, `ADJUSTMENT_MODE_*` (const ints, not an enum),
  `RQHasCap` calls and the widget flags each unit uses.
- **Sound IDs within a bank do have DWARF names.** This corrects the "no DWARF names" claim in the 2026-11-05-1054
  entry. `Code/Audio/PC/Sounds.h` in `build/dwarf-headers` has one enum per bank (`enum GENRL_FRONTEND_GAME {
  SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, ... }`), and the Audio units' DWARF lists the banks' enums they use
  (AEVehicleAudioEntity alone has 18). None of them is in `src/` yet.
- **Some of our anonymous enums have other names than the DWARF's.** The same diff shows CUs across the tree with
  `STREAMING_NOTLOADED` where the original has `STRINFO_NOTLOADED`, and `TASK_PRIMARY_PHYSICAL_RESPONSE` where it
  has `TASK_PRIORITY_PHYSICAL_RESPONSE`. Both are probably the same enums under names chosen before #2115 emitted
  anonymous enums (**unconfirmed**: compare their values in `build/dwarf-headers`).
- A name the original's unit doesn't have can stay a macro: `#define` adds no debug info. AESoundManager's
  `SOUND_*` environment bits and AEStreamingChannel's `STREAM_STATUS_*` were anonymous enums the original units
  lack. They're macros now.

**Next**

- `Audio/PC/Sounds.h` into `src/`, and the sound IDs by name (each unit's DWARF says which banks' enums it named).
- `AE_SOUND_NOT_PLAYING`.. (AESoundManager.h, DWARF anonymous): which field uses it is still to be found.
- After #2117: `EE_DOING_NOTHING` in MobileMenu, the float stats (`PROGRESS_MADE`..) in Telemetry,
  WidgetButtonBasketballShoot, WidgetTapMeter and WidgetPlayerInfo, and `Menus.cpp`'s `aScreens[NUM_MENU_PAGES]`.
