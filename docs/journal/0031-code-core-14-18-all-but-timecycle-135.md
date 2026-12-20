# 2026-10-19: Code/Core (14/18), all but TimeCycle (#135)

**Done**

- `Code/Core/Timer.cpp` (17 functions), `user.cpp` (14) and `VarConsole.cpp` (no code) build from source; the
  library is identical with 48 units from source. Left: `TimeCycle.cpp` (a 4.5 KB static initializer and the
  5.5 KB `CalcColoursForPoint`). Stacked on #223.
- New partial headers: `Renderer/specialfx.h` (the four `COLMISSION*` colours every including unit constructs),
  `Control/onsctime.h`, `Control/entryexits.h`, `Core/zones.h`, `FrontEnd/hud.h`, `Core/user.h`,
  `skeleton/skeleton.h` (`RsTimer`), `OSWrapper/OS_BASE/OS/OSTime.h` (`OS_TimeAccurate`).

**Learned**

- `tools/defsites.py`'s "inline" for a function in a `.cpp` means it was also inlined somewhere, not that it was
  declared `inline`: adding the keyword put `GetOSWPerformanceTime` in a COMDAT section and broke the relink.
- `specialfx.h` defines `static const CRGBA COLMISSIONMARKER(255, 0, 0, 255)` and three more, so every unit that
  includes it has four 4-byte statics and a static initializer calling `CRGBA`'s out-of-line constructor.
- `CTimer` on Android keeps PC's logic under other names: `timerDef.GetTime`/`millisecondRatio`, and statics
  `gSuspendDepth`, `gTimerRunning`, `oldTimerValue`, `suspendTimerValue`.
- The line table showed `Initialise`'s chained assignments (four "previous time" fields on one line).

**Next**

- `TimeCycle.cpp`, `Game.cpp`, `Main.cpp`; chunks with smaller units.
