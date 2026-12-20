# Code/FrontEnd loadingscreen (chunk #60, 1 of 3)

## Done

- `src/Code/FrontEnd/loadingscreen.cpp`: all of `CLoadingScreen` (21 functions with the static constructor and the
  splash array's destructor). `loadingscreen.h` is now the whole class, with the header inlines `IsActive` and
  `Pump` (from the code they left in `CStreaming`, `CAEAmbienceTrackManager::Service` and `Idle`).
- `sprite2d.h`: `CSprite2d::InitPerFrame`.

## Learned

- `bLoadingScene` is `extern "C"` (`streaming.cpp`), `Pump_SwapBuffers` is C++ (`Main.cpp`).
- `GetClockTime` and `StartFading` are defined after their users in the `.cpp` but the module emits them where they
  were first referenced (LLVM keeps functions in creation order), so writing the functions in the original's line
  order is enough.
- Two layout symptoms: `docs/symptoms/condition-chain-sinking.md` and `docs/symptoms/next-index-bound-layout.md`.
- `NewChunkLoaded` divides the count from before its increment; written as `(m_numChunksLoaded - 1)` after the
  increment (unconfirmed that the original reads like that; it matches).

## Next

- `MenuSystem.cpp` (29 functions); `Menus.cpp` has no code (the `aScreens` table only).
