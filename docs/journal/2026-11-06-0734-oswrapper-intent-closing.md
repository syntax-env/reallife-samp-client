# 2026-11-06: OS wrapper intent, the closing pass (#1500)

**Done.** The line-by-line read of the OS wrapper's remaining files (the JNI wrappers war_media, war_game_service,
war_billing, war_gamepad, war_http; ANDKeyboard, ANDGameService, ANDBilling, ANDService, ANDMovie, ANDSystem,
ANDLanguage, ANDTiming, ANDGamepad, nv_event's JNI side, nv_syscaps, nv_util, nv_file, TouchSenseImm) and dwcmp's
list for OSWrapperInt.o: 481 to 516 of 535 functions clean (`-a --types --inlined`); cuenums was already clean.
Locals and helpers the DWARF has (OS_GamepadIsConnected in AND_KeyboardEvent, OS_ScreenGetWidth/Height in
AND_PlayMovie, TouchSense::deleteInstance in NVEventShutdown), ANDFile's handle casts where the DWARF has no local,
comments on the haptics thread and multitouch, and `original bug:` notes (OS_GetDateTime's centiseconds, the leaked
leaderboard queries and scores, TouchSense's unclosed IVT file, OS_FileGetDate's leaked path).

**Learned.**
- An unconditional call before `if (p) *p = call();`, with the test, store and call on one line (columns) and no
  local in the DWARF: an `else` making the same call reproduces both, as SimplifyCFG hoists the identical calls above
  the test (OS_SystemMemoryStats; unconfirmed, but the earlier `int available = call();` contradicted the DWARF).
- An unused DWARF local holding a sum of `strlen`s (OS_FileGetDate's strSize) can't feed the malloc: armv7 matched,
  arm64 didn't (an `int` sum is sign-extended there, the original adds the `size_t`s). `make ARCH=arm64` caught it.

**Left (explained in #1500).** findDataString's len/pc (a reshaped loop bound), OSArray::Remove(index, count)'s
local i (LIBArray.h, shared), location-list and first-DBG_VALUE order hints, one tail-merged call's line, and the
array destructor's inlined ~ButtonContainer<3>.
