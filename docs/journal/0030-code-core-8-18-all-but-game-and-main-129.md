# 2026-10-19: Code/Core (8/18), all but Game and Main (#129)

**Done**

- `Code/Core/General.cpp`, `Globals.cpp`, `inifile.cpp`, `KeyGen.cpp`, `LoadMonitor.cpp`, `localisation.cpp`,
  `MapStats.cpp` (no code), `ModelIndices.cpp` and `obrstr.cpp` build from source (47 functions, plus
  `CIniFile::LoadIniFile` taken from its piece, see below); the library is identical with 45 units from source.
  Left in the chunk: `Game.cpp` and `Main.cpp`, which call into about a hundred classes (several, like `CCamera`,
  needing full layouts). Stacked on #222.
- `tools/graft.py` drops mergeable string sections nothing references.
- New headers: `Core/inifile.h`, `Core/LoadMonitor.h`, `Core/obrstr.h`, `Core/controllerconfig.h`,
  `FrontEnd/Frontend.h` (`CMenuManager`'s full layout), `Renderer/sprite2d.h`; `ABS`/`MIN`/`MAX` macros in
  `Maths.h`; declarations in `fileMgr.h`, `carctrl.h`, `population.h`.

**Learned**

- `CGeneral`'s clamps and `ABS` leave no inlined-call record in the DWARF: macros, not `CMaths` functions.
  `GetRadianAngleBetweenPoints` keeps its odd `π/2` arithmetic literally (`π/2 − t + π/2`), as there's no
  fast-math to fold it.
- `CIniFile::LoadIniFile`'s `SetDir("")` points into `Init_overlay.o`'s strings: the original link tail-merged the
  empty string there. The relink can't reproduce that while the pieces' strings aren't mergeable, so the function
  (which matches) comes from its piece (`config/nonmatching.csv`; `docs/source-layout.md`, Next).
- `strcat(s, "  ")` is folded into two stores, but the `"  "` constant stays in a mergeable string section that
  would have moved `Profile`'s strings in the relink; the original had merged it away, hence the graft change.
- The line table placed the clamps (`MAX` then `MIN` on two lines) and the store orders of `CLocalisation`'s
  setters, and showed `CLoadMonitor::EndFrame` multiplying in both branches.

**Next**

- `Game.cpp` and `Main.cpp` to finish #129; the remaining `Code/Core` chunks; cleanups #217 and #219.
