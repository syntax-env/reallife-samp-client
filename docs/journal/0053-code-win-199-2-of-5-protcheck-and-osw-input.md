# 2026-10-20: Code/win (#199, 2 of 5), protCheck and osw_input

**Done**

- `Code/win/protCheck.cpp` (5 functions: the SecuROM test stubs and trigger/trap display) and `osw_input.cpp`
  (`RsKeyToOSWKey`, a 1019-entry jump table) build from source.
- (**Corrected** in the osw/event entry above: `event.cpp` matches at `-O2` with zero-based loops; no `-O3`.)
- `Code/win/event.cpp` is in `wip/`. `AttachInputDevices` matches, but `PadHandler` only matches when the unit is
  compiled at `-O3`. At `-O2`, clang keeps the loops over the 16 joypad buttons that the original unrolls. Recorded as
  an unconfirmed per-file override in `docs/toolchain.md`.
- Corrected the unit count: 113 units build from source (the docs said 112 before this chunk; one of the earlier
  counts was one too high).
- Headers:
  - The reference's `Renderer/font.h` (with `AsciiToGxtChar`) and `OS/OSKeyboard.h`.
  - `CControllerConfigManager` (layout-complete), `ControlsManager` and `rwstrcmp`.
  - Inline `CPad::GetMapPadOneToPadTwo`.
- Removed `bamesh.cpp`'s own `RWMESHGLOBAL`, which duplicated the one `bamesh.h` got in #31 and warned.

**Learned**

- Two symptom rows (`docs/decompiling.md`): the constant a `switch` jump table loads first comes from the first case
  in the source; and checking `-O3` when the original unrolls a loop of calls that ours keeps.
- Small string constants used by one function go into its literal pool (`adr`), as clang 5 promotes them. Our
  compiler does the same, so `sprintf` formats need nothing special.
- `-O3` makes the units that don't match yet worse (`openglpipe.cpp` 13/20, `InteriorShop.cpp` 7/10), so the game
  as a whole is `-O2`.

**Next**

- `Code/win/GameState.cpp` (a switch on `gGameState` and the save/restart helpers) and `osw.cpp` (#199); then see
  whether they need `-O3` too.
