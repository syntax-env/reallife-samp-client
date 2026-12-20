# 2026-11-03: carai.cpp's car missions and temp actions from the DWARF (#317)

**Done**

- `autopilot.h`: the DWARF's two anonymous enums for `CAutoPilot::Mission` (`MISSION_NONE` .. `MISSION_ESCORT_FRONT_FARAWAY`,
  0-68) and `TempAction` (`TEMPACT_NONE` .. 24), declared in the original's AutoPilot.h at lines 46 and 121 (both
  fields are `Int8`).
- `carai.cpp`: every literal mission and temp action (89 + 44 comparisons and assignments, 46 mission `case` labels)
  and the status literals (`STATUS_GHOST` case, 7 status tests) use the names.

**Learned**

- The names fit the code they label: missions 2/3 (`MISSION_RAMPLAYER_FARAWAY/CLOSE`) measure the distance to the
  player, temp actions 7/8 are `TEMPACT_TURNLEFT/TURNRIGHT`.
- Other units still write missions as literals with the name in a comment (Automobile.cpp, TaskBasic.cpp, World.cpp):
  they can use the enum now.

**Next**

- #317: autopilot.cpp and bridge.cpp; carai.cpp's DrivingMode and wanted-level switches (no DWARF names checked).
