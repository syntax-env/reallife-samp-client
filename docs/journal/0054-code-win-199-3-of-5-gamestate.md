# 2026-10-20: Code/win (#199, 3 of 5), GameState

**Done**

- `Code/win/GameState.cpp` (6 functions: `IsPlayingGame`, the `gGameState` switch `DoGameState`, `DoGameRestart`,
  the empty `SaveCheckpoint`, `SaveGameForPause` and `IsSaveGameForPause`) builds from source at `-O2`. 114 units now
  build from source.
- Headers:
  - The `MobileMenu` class with its full layout and inline `IsActive`, and `gMobileMenu`.
  - The reference's `OS/OSPointer.h`.
  - Inline `CPad` key and mouse helpers: `GetReturnJustDown`, `GetAltJustDown`, `GetTabJustDown`, `GetKeyJustDown`,
    `GetLeftMouseButtonJustDown`.
  - Inline `CGenericGameStorage::Get/SetStorageFailed` and `OSArray::n`.
  - Declarations for `AudioEngine`, `CLoadingScreen::SetChunksToLoad`/`DoPCScreenChange`, `CHud::SetHelpMessage`,
    `CMenuManager::UnloadTextures` and `CControllerConfigManager::GetJoyButtonJustDown`.

**Learned**

- `SaveGameForPause`'s save-slot test only matched with its state tests grouped as
  `!(state == eCheckpointSave || state == eOddjobSave) && state != eStartmissionSave && mission && state != eExitSave`.
  Every flat ordering of the same tests (with `&&`, `&` or separate `if`s) stayed 23 or more bytes off. Symptom row
  in `docs/decompiling.md`.

**Next**

- `Code/win/osw.cpp` (#199, about 37 functions, 3.6 KB), then `event.cpp` once there's a way to compile one unit at
  `-O3`.
