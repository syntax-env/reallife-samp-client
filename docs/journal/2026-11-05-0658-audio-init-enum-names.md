# 2026-11-05: audio initialisation state names (#299)

**Done**

- `AudioEngineInit_overlay.cpp`: nine function-local literal replacements use existing names:
  `RADIO_STOPPED`, four stores of `RADIO_TRACK_TYPE_NONE`, `BASS_NORMAL`, `DJ_BANTER_TYPE_NONE`,
  `CUTSCENE_STOPPED` and `AMBIENCE_STOPPED`. No headers, declarations or types change.
- Both originals' DWARF confirms the values 7, 6, 0, 3, 8 and 8 respectively. The existing definitions are in
  `AERadioTrackManager.h`, `AECutsceneTrackManager.h` and `AEAmbienceTrackManager.h`, already included by the unit.
- Windows NDK r15c whole-unit checks match 19/19 functions on both ABIs: 3,574/3,574 bytes on armv7 and
  3,940/3,940 bytes on arm64. Independently compiled before/after objects have byte-identical allocated sections
  (four on armv7, six on arm64) and identical resolved relocation targets, offsets, types and addends
  (206 on armv7, 286 on arm64).
- Formatting and `git diff --check` pass. No shared header changes, so unrelated drafts' inputs are unchanged.

**Integration pending**

- Full source/piece library relinks on both ABIs await the coordinator's fresh upstream baseline. This branch is
  based on clean upstream `1d50cacb`, which adds the font cleanup to `7832a61d`; a baseline at the older commit
  needs that font unit rebuilt from this branch as well. The PR remains draft until both candidate complete
  library comparisons pass.

**Next**

- #299 remains open for any other constants in this unit. This pass introduces no new names or enum values.
