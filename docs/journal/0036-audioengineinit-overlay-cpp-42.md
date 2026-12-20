# 2026-10-19: AudioEngineInit_overlay.cpp (#42)

**Done**

- `Code/Audio/AudioEngineInit_overlay.cpp` builds from source (19 functions: `CAudioEngine::Initialise` and the
  initialisers it inlines, from the radio track manager to the audio entities' static ones); the library is identical
  with 74 units from source.
- New partial headers from the DWARF (layouts checked): the audio engine, hardware, track managers, frontend, script,
  collision, door, explosion, fire, weather and water cannon entities, `IOPAudioRPC.h`, `AEStreamThread.h`, OpenAL's
  `alc.h`, `FrontEnd/loadingscreen.h`, `Audio/PC/ModelToVoice.h`. `CAEPhysicallyPlayingSound`'s constructor and
  destructor are inline and empty (no symbols for them anywhere; the `new[]` has an array cookie).

**Learned**

- `CAEAudioUtility::StaticInitialise` writes `m_sfLogLookup[1][1]` in its loop, not `[i][1]` (gta-reversed has the same
  bug): LLVM sinks the store out of the loop, so only the last `log10f` is left.
- The symptom table has four new rows: a `char` store blocks SLP vectorisation of the int stores around it, an inlined
  helper's early `return` versus `break` changes jump threading in its callers, and store orders can be brute-forced.
- `CWeaponEffects::Render` (3.7 KB, #198) has no reference source: gta-reversed leaves it unreversed, and the mobile
  version adds coop crosshairs and triangle markers. Parked; `WeaponEffects.cpp`'s other ten functions are simple.

**Next**

- `WeaponEffects.cpp`'s `Render` when there's time for a long one; the unclaimed chunks are now all 5.5 KB or more
  (`trafficlights.cpp` #109, `fluff.cpp` #70, `RWMBR/SDK/world` (2/5) #28 are the smallest).
