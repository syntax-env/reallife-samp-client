# 2026-11-04: arm64 for the platform units (#1759, #1788, #1873, #1888, #1908, #1923)

**Done** (PR #1944; armv7 identical, `make ARCH=arm64` identical)
- `DWORD` (`src/Code/MSVC PC files/msvc_pch_emu.h`) is per-architecture: `unsigned int` at line 245 in the arm64
  DWARF, `long unsigned int` at line 247 in the armv7 one. Fixes `JoyStruct` (osw, ControllerConfig) and the Audio
  loaders' layouts.
- `RenderQueue::ApplyQueued`'s atomic add on `mainPointer` is pointer-wide (`u_native *`): arm64 does a 64-bit
  `ldaxr`/`stlxr`. Seven RenderWare units link on arm64 from it.
- `CKeyArray::Load` (text.cpp) was per-architecture in the original: the arm64 DWARF has its own locals (`tmpBuffer`,
  `pTempMem`, a block's `C`) and lines (76-92 against armv7's 95-114). On arm64 it reads the file's 8-byte entries
  into a buffer and widens them into 16-byte `CKeyEntry`s.
- The OS wrapper's unity build has no TouchSense on arm64 (no `TouchSenseImm.cpp` in its DWARF, no line 476 in
  `NVEventShutdown`): both are under `#if !defined(__aarch64__)`. 492/538 to 504/515 functions on arm64.
- `osw.cpp`'s `OS_GamepadIsConnected` and `OS_SystemCheckPause` return `bool` (DWARF; armv7 couldn't tell).
- The DWARF's locals fixed several arm64-only differences: an `int len` sign-extended into `malloc` (`War_HttpGet`,
  `War_HttpPost`), `int size` (`NVEventLoadFile`), `bool ret` (`WarBilling_RequestPurchase`).
- Statement shapes from the line tables: positive `if`s where the original's condition column says so
  (`LIB_PointerGetCoordinates`, `OS_GamepadButton`), `if`/`else` for bool ternaries
  (`docs/symptoms/arm64-bool-select-kept-means-if-else.md`), store orders (`psInitialize`, `JNI_OnLoad`).
- `eecdstream_osw.o` and `event.o` link on arm64.

**Learned**
- `tools/split64.py` stops four of these units linking although every function matches (jpeg, skeleton, osw;
  text has one function left too): a literal or constant the original merged into another object's copy that the
  split writes as plain `.rodata`. (1) `bastream.o`'s `"wb"` after a jump table: `_string_start` rejects a section
  whose only string is 2 characters (`end - i < 4`). (2) `VehicleModelInfo.o`'s strings (`"pedal_r"`, which hosts
  skeleton's `"r"` as a suffix) and `text.o`'s own strings stay plain. (3) `OpenALSoftInt.o` is one of the 3 objects
  written without split-out pools (section counts), and osw's `0.4f` merged into it.
- Scratch compiles of the OS wrapper's unity build need `-Isrc/OSWrapper/OS_AND/BUILD/jnilibs -Ithirdparty/nvidia-tegra
  -Ithirdparty -DNDEBUG` (from `build/units.mk`). Sources copied under a long path fail under wine (MAX_PATH): copy a
  tree under `build/` instead.

**Next**
- #1759: 11 functions left (`OS_FileOpen`, `War_HttpGetData`, `AND_GamepadUpdate`, `AND_KeyboardEvent`,
  `OS_KeyboardRequest`, `OS_FileListUserFiles`, `nvGetSystemCapabilities`, `AND_CurrentThreadAffinityMask`,
  `NVEventJNIInit`, `logExtensionsStrings`, `NVEventMultiTouchEvent`); most are a few instructions off, try the DWARF's
  locals first.
- `GameState.cpp`'s `SaveGameForPause`: the original's condition is laid out differently (lines 529-550, columns 30
  and 88 on one line).
- `text.cpp`'s `CKeyArray::BinarySearch`: the original keeps a branch to a shared `ret`; its body has other lines
  (347-393) and an unused `CompareResult`, which changes the code when declared (unconfirmed where).
- The split64 limitations above, for its owner.
