# 2026-11-05: glass.cpp's audio events, accident types and surface type from the DWARF (#313)

**Done**

- glass.cpp's `AudioEngine.ReportGlassCollisionEvent` calls name their events from `GameAudioEvents` (the DWARF's
  enum, already in `Audio/PC/GameAudioEvents.h`): 123 is `AUDIO_EVENT_GLASS_HIT`, 126 `AUDIO_EVENT_GLASS_BREAK_FAST`
  and 127 `AUDIO_EVENT_GLASS_HIT_GROUND` (eight calls).
- `CGlass` gets the DWARF's anonymous enum in the class (`glass.h:93`), `GeneratePanesForWindow`'s accident types:
  `ALL_AT_ONCE` 0, `SLOWLY_FROM_POINT` 1 (each pane starts falling later the farther it is from the collision point)
  and `SMASH_CAR_WINDSCREEN` 2 (`CarWindscreenShatters`' call). The four calls and the switch on `TypeOfAccident`
  use them.
- `CGlass::BreakGlassPhysically`'s test sphere gets `SURFACE_TYPE_DEFAULT` (0) for its surface type.
- Checks: `make` is identical, the format check passes, and glass.cpp's arm64 code is unchanged.

**Learned**

- glass.cpp's compile unit has nine enumeration types; the accident types are the only one of glass.h's. No DWARF
  names for the sphere's piece type 0, the temporary vertex buffer's split (1024/1536 vertices, 2048/3072 indices),
  the pane count 45, the entity list's 32 or `NumberMultiplier`. gridref.cpp, lightning.cpp and Lines.cpp have no
  literals with DWARF names (Lines.cpp's `RwIm3DTransform` flags are 0).

**Next**

- Nothing left in #313's decompiled units that the DWARF names.
