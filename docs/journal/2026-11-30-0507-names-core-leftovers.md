# 2026-11-30: #2815, ControllerConfig, Main, FileLoader_overlay and the weapon-slot and ground-z follow-ups

**Done**

- ControllerConfig.cpp: the pad button and stick values are Pad.h's `PAD_BUTTON_PRESSED` (57) and
  `PAD_STICK_MAX` (24); `InitDefaultControlConfigJoyPad`'s cap of 16 is `JOYBUTTON_SIXTEEN` (the original's enum,
  already in the unit's DWARF through `NO_JOYBUTTONS`, and the unit's own loops already use it there); the action
  names' 40 characters are `CONTROLLER_ACTION_NAME_LENGTH` in controllerconfig.h (ours).
- Main.cpp: `FPS_SAMPLE_COUNT` (ours) for the frame-time ring, `DEFAULT_SCREEN_WIDTH`/`_HEIGHT` for the FPS text.
- FileLoader_overlay.cpp: `PATH_NODE_LINES`, `MIN_LOD_DISTANCE`, `STREAMING_SECTOR_SIZE` (ours).
- Ped.cpp, script2, script6 and pickups: the weapon-slot loops' 13 is `PED_NUM_WEAPON_SLOTS`. carctrl.cpp's
  local copy of `FIND_GROUND_Z_BELOW` is gone (it includes script.h, which defines it).

**Learned**

- Main, Pools and FileLoader_overlay have MemInfo.h's memory-id enum only in the original's DWARF: the original
  passed those ids somewhere that left no code (a release-build no-op). Naming can't bring them back without
  inventing calls, so they stay out.
- Pools' sizes, Clock's 60s, General and LoadMonitor read fine as they are; KeyGen has no literals.

**Next**

- Camera.cpp's FOV values and the `Process_*` functions, a group at a time.
