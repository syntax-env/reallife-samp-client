# 2026-11-03: Frontend_PC.cpp's frontend audio events named (#306, part)

Session: ai_2.

**Done**

- `Frontend_PC.cpp`'s ten `ReportFrontendAudioEvent` calls use `GameAudioEvents.h`'s names (the DWARF's
  `GameAudioEvents`, the original's `Audio/PC/GameAudioEvents.h:13`): `AUDIO_EVENT_FRONTEND_SELECT` (6),
  `_ERROR` (2), `_HIGHLIGHT` and `_NOISE_TEST`. `make` stays identical.

**Learned**

- Other units still pass the events as literals: `pickups.cpp` (20), `AEScriptAudioEntity.cpp` (14),
  `AERadioTrackManager.cpp` (14), `AudioEngine.cpp` (10), `AEPoliceScannerAudioEntity.cpp` (5),
  `WidgetHelpText.cpp` and `MenuSystem.cpp` (4 each), `darkel.cpp` (3), `PlayerPed.cpp` (2).

**Next**

- #306: its HUD colour index once the `HUD_COLOUR_*` enum (#1417) is on `main`, and the other files in the chunk.
