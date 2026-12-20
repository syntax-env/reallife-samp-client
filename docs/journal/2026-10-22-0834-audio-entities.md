# 2026-10-25: Audio chunk #34: six units from source, AEAudioHardwarePC and AECollisionAudioEntity to wip

**Done**
- From source: `AEAudioUtility`, `AECutsceneTrackManager`, `AEDataStream`, `AEDoorAudioEntity`,
  `AEExplosionAudioEntity`, `AEFireAudioEntity`.
- To `wip/Code/Audio/`: `AEAudioHardwarePC` (55 of 58) and `AECollisionAudioEntity` (17 of 19).
- Headers: inline `CAEAudioHardware` destructor, `CAECutsceneTrackManager` constructor/destructor and
  `gBeatTrackLookup`, `CAEStreamTransformer` constructor/destructor (an empty inline destructor drops the atexit
  registration from the static init), new `CollisionLookup.h`. `make` stays identical.

**Learned**
- A `switch` case's position decides the literal pool order (`CAECutsceneTrackManager::Service`: the PLAYING case
  last, as the line table has it).
- Some float constants are written one ulp off their decimal (`0.060000002f`) or as folded expressions
  (`3.0f + 0.0f` kept as an add): take them from the binary, not the decimal you'd expect.

**Next**
- More chunks.
