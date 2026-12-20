# 2026-11-05: the OS wrapper's locals take the DWARF's names (#1500)

**Done**

- `Code/Android/OSWrapperInt.cpp` (the OS wrapper's unity build): every local `tools/dwcmp.py -a` paired as
  `missing:X extra:Y` (one of ours where the original has another name, same type and place) now has the DWARF's
  name, across war_media, war_game_service, war_gamepad, ANDThread, ANDGamepad, ANDKeyboard, ANDGameService,
  ANDService, ANDFile, ANDBilling, LIBZipFile and the NVIDIA helpers the unit decompiles (nv_event, nv_thread,
  nv_util, nv_apk_file, TouchSenseImm). Locals the DWARF lists and the source had folded into a call
  (`JNIEnv *env = NVThreadGetCurrentJNIEnv();` in the war_media wrappers, the semaphores' `int ret`) are declared.
  dwcmp's clean functions: 364 to 479 of 538; bytes unchanged on armv7 and arm64.
- `NV_EVENT_WAIT_FOREVER` (the DWARF's anonymous enum in nv_event.h) is back, used by ProcessEvents; cuenums now
  lists only nv_file.cpp's `APK_FILE`/`STD_FILE` as missing (open PR #2195).
- Comments from a read of the file, thread, input, zip and event-queue code, with the original bugs it found.

**Learned**

- dwcmp's `missing:`/`extra:` pairs on a unit that was never renamed are mostly naming, not shape: in this unit
  every rename and every added `env`/`ret` local compiled to the same bytes. A `calls-missing:` can be a helper the
  source spelled out: `Min<int>` (ANDGameService.cpp:8 in the DWARF) and NvAPKTell's `NvAPKSize` call.
- An inlined function's local that sits in a lexical block of its own in the DWARF (ANDMutex's constructor's `ret`)
  needs braces in the source; a checking macro would explain it (unconfirmed).
- Renaming identifiers with a regex: keep string literals out (a JNI class name, `"com/.../WarMedia"`, was renamed
  with its local once, and `make` caught it through `.rodata.str1.1`).

**Next**

- Still different in dwcmp: OS_FileGetDate's `strSize`/`basepathLen`, AND_KeyboardGetChar's `ret`/`keyToUpper`,
  scanForEvents' loops, NVEventWaitForEvents without `q`, APKFile/ZIPFile local orders, the war_game_service locals
  whose declarations would move `__LINE__` (`newScore`, `jplayedMS`).
