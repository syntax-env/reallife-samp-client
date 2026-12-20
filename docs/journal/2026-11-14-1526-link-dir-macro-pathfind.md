# 2026-11-14 15:26: the link-direction macro moves to pathfind.h (#2577)

**Done**
- Moved `DIRB_TO_FLT` (name ours, unconfirmed; PC's placeholder is `UNK_MACRO_422760`) with its comment from
  carctrl.cpp to `src/Code/Control/pathfind.h`, above `CCarPathLink`, as the PC repository did
  (Almamu/gtasa-pc-matching#2475), and used it at the other sites the maintainer pointed out on #2577:
  `CAutoPilot::ModifySpeed` (the four Dir lines and the four CalcSpeedScaleFactor arguments,
  `DIRB_TO_FLT(pOldLink->DirXb) * InvertDirOldLink`) and `CTrafficLights::ShouldCarStopForLight` (six
  `* DIRB_TO_FLT(pLink->DirXb)` products, Android's brackets dropped).
- Same bytes: `make` and `make ARCH=arm64` identical (every unit that includes pathfind.h rebuilt), funcdiff 154/154 in
  autopilot.o, trafficlights.o and carctrl.o. `dwcmp -a --types --inlined --scopes` and `cuenums.py --all` are as
  before for the three objects; only the "ours ~line" numbers move (carctrl.cpp lost the define's six lines).

**Learned**
- The maintainer's columns check out with `lines.py --cols`. ModifySpeed (autopilot.cpp:49-52 in the original): the
  load, `vcvt` and 0.01f `vmul` at 12, the outer `*` at 41 and the Invert at 43. Ours was `15x3 25x2 31 39 41x5`
  before and is `15x6 44 46x5` now: the same rows, 3 columns of indent to the right. The CalcSpeedScaleFactor
  arguments (:67/:68: 19x4 48 50x3/4, then 68/97) now give 57x4 86 88x3/4, one argument per line, because
  clang-format can't fit two at our indent. ShouldCarStopForLight (:358/:359, :407/:408, :459/:460): the original has
  `...61 63x5 89`, and ours went from `71 74x2 81 87x2 96` to `71 73x5 99`, the macro two columns after the outer `*`.
- pathfind.h's lines aren't the original's (FindLinkPointer is at 629 there, 365 here), so the seven new lines change
  nothing to check.

**Next**
- Nothing for the macro. Its real name is still unknown.
