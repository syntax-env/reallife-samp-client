# 2026-10-20: Code/win (#199, 5 of 5), osw and event

**Done**

- `Code/win/osw.cpp` (40 functions: the `ps*` platform hooks, `InitialiseLanguage`, `MainGameFunc`, the
  `OS_Application*` entry points, `DoesPadHaveInput` and `CapturePad`, plus the globals) builds from source at `-O2`.
  `Code/win/event.cpp` (2 functions) moves from `wip/` to `src/` at `-O2`: its button loops match once written from 0
  (`for (ButtonNum = 0; ButtonNum < 16; ButtonNum++)`, with `ButtonNum + 1` as the button). 116 units now build from
  source, and #199 is complete.
- Headers:
  - The reference's `win/win.h`, `MSVC PC files/msvc_pch_emu.h`, `OS/OSEvent.h` and `OS/OSLanguage.h`.
  - Partial `Animation/CutsceneMgr.h` (`IsCutsceneRunning`) and `FrontEnd/TouchInterface.h`.
  - Inline `MobileSettings::Set` and `Setting::Set`, and `rwstrchr`.
  - `MousePointerStateHelper`, and declarations for `CMemoryMgr`, `RenderQueue::Initialize`/`Kill`,
    `CText::Unload`, the `CControllerConfigManager` set-up functions and `SCCloudSaveStateUpdate`.

**Learned**

- `funcdiff.py` doesn't check data relocations. With `psGetMemoryFunctions`' table filled with libc's
  `malloc`/`free`, every function matched but `make` showed `.rel.dyn` differing; the table holds `CMemoryMgr`'s
  functions.
- `CapturePad` ORs each button bit without branching: `joyState |= OS_GamepadButton(...) ? K : 0;`.
- In a `switch` that stores rather than returns, the value loaded before the jump table came from the second case.
- `IsCutsceneRunning()` reads only `ms_running`; the line table showed the caller testing `IntroTextIsActiveHack`
  itself.
- `event.cpp` never needed `-O3`. Clang 5 fully unrolls a loop at `-O2` only if its estimated cost stays under 150
  (300 at `-O3`). Writing the loops from 0 brought them under it. `-mllvm -unroll-threshold=N` shows how far over a
  loop is: 160 unrolled the 15-call loop, 170 both.
- Four new or extended symptom rows in `docs/decompiling.md`.

**Next**

- The next chunk.
