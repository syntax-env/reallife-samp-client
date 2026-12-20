# 2026-10-19: Per-unit reports, four more units

**Done**

- `make` reports per decompiled unit when the library doesn't match (`funcdiff.py --list`, fed by
  `build/decompiled.txt` from `configure.py`); `make diff` runs that check on its own.
- Four stubbed-out units: `Control/bridge.cpp` (ten `.bss` statics), `Core/ps2keyboard.cpp`, `Renderer/rubbish.cpp`,
  `Vehicles/cranes.cpp`. `src/Code/Core/dma.h` has the game's typedefs. Library identical with all six units.

**Learned**

- Clang lays out a unit's globals in `.bss` in definition order, so the order of the definitions follows from their
  addresses.

**Next**

- Units needing real headers: `Renderer/color.cpp` (RenderWare's `RwRGBA` union), `Audio/AEAudioEntity.cpp`
  (`CAESound`'s layout), `Core/ModelIndices.cpp` (a table of `MI_*` globals). Then a chunk plan for GitHub issues,
  to agree with the user.
