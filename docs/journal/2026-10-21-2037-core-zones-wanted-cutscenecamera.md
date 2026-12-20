# Code/Core: zones, Wanted and cutscenecamera from source (#139)

## Done

- `src/Code/Core/zones.cpp`: 23 functions, all matching but `CTheZones::FillZonesWithGangColours` (same size,
  two registers swapped in the blue table's loads; in `config/nonmatching.csv`).
- `src/Code/Core/Wanted.cpp`: all 34 functions.
- `src/Code/Core/cutscenecamera.cpp`: all 5 functions (the camera spline loader, the two spline evaluators and
  `CCam::Process_FlyBy`), one with a FAKEMATCH (below).
- Headers: `zones.h` regenerated from the reference, `Wanted.h` (`PoliceBackOff` inline, Wanted.h:136),
  `Audio/PC/GameAudioEvents.h` from the reference (for `AUDIO_EVENT_CRIME_COMMITTED`), declarations in `Stats.h`
  (`SetNewRecordStat`), `darkel.h` (`Status`), `gangwars.h`.

## Learned

- Tail recursion: `CWanted::CanCopJoinPursuit`'s displacement loop only matched as a function that calls itself at
  the end (`docs/symptoms/tail-recursion-loop-reloads-counter.md`).
- Function order follows first references even when the optimiser removes them: an empty `CheckZonesForOverlap`
  must still call `ZoneIsEntirelyContainedWithinOtherZone` in a dead loop, `GetNavigationZone` must be used in
  `DoesPointLieWithinZoneWithGivenName`, and `CWanted::Reset` calls the empty `ResetPolicePursuit`
  (`docs/symptoms/function-placed-by-removed-call.md`). `funcdiff` doesn't see this; `make` does.
- `CMaths::Max(0.0f, x)` and `CMaths::Max(x, 0.0f)` compile differently (select vs `vmax`).
- `if (flag == false)` and `if (!flag)` lay out the blocks in opposite orders.
- `MAX_CUTJUMP_TIME` is an `extern "C"` global defined in `cutscenecamera.cpp` (32.0f); the original's statics in
  `Process_FlyBy` are function-static (`ArrayMarkerSource`... in `.bss` in declaration order, `FirstFOVValue` only
  written, so it's gone).
- The switch over crime types in `CWanted::ReportCrimeNow` became a float lookup table (`m_nWantedLevel +=
  Multiplier * N` in each case); `SetWantedLevel`/`SetMaximumWantedLevel`'s switches became integer tables.

## Decided

- `CCamera::LoadPathSplines` matches with a FAKEMATCH: the original reloads `m_arr_PathData` right after writing
  element 0 of the array it just allocated; nothing natural found made clang reload it (cleanup issue opened).

## Next

- `AnimManager.cpp` for #119, then other chunks.
