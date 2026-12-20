# 2026-11-30: names in OSWrapper and Bugstar (#2815)

## Done

- Names ours (none of these units has an enum or constant "only in the original"): `ANDFile.cpp` (async read
  budget, path slack, directory listing sizes), `LIBZipFile.cpp` (zip signatures, the in-memory index limit, open
  retries), `ANDMain.cpp` (pointer lift distance, low-memory limit, pause sleeps), `ANDTiming.cpp`,
  `TouchSenseImm.cpp` (priorities and delay), `nv_event.cpp` (Android's ACTION_POINTER_UP/ACTION_POINTER_2_UP),
  `nv_syscaps.cpp` and `BugstarPC.cpp` (the default port).

## Learned

- `deltaTime * 768.0 * 1024.0` can't become `deltaTime * RATE` with `RATE (768.0 * 1024.0)`: that reassociates a
  double product. The name covers the 768.0 alone.

## Next

- `Code/Network/NetMessages.cpp`'s panel masks and shifts want DamageMgr.h's names (another directory).
  `Code/Android/OSWrapperInt.cpp` and `Code/IOP` have nothing left to name.
