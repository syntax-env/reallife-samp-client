# Code/Control restart, remote and replay from source (#94)

## Done

- `src/Code/Control/restart.cpp`: all 9 functions of `restart.o` match.
- `src/Code/Control/remote.cpp`: 1 of 3 functions matches. `GivePlayerRemoteControlledCar` and
  `TakeRemoteControlOfCar` are the same size and in `config/nonmatching.csv`: the `AutoPilot.ActualSpeed` store is
  scheduled before the `TempAction` store in ours, and no statement order or assignment chain changed that.
- `src/Code/Control/replay.cpp`: no code survives.
- `wip/Code/Control/record.cpp`: 26 of 29 functions match. Its first comment lists what's left: `RestoreInfoForCar`
  and `Load` differ in size, `InterpolateInfoForCar` in scheduling.
- Headers: `restart.h`, `remote.h`, a partial `Vehicles/train.h` (members, `FindPositionOnTrackFromCoors`,
  `MarkSurroundingEntitiesForCollisionWithTrain`), `CTheZones::GetLevelFromPosition`, inline
  `CVehicleStateEachFrame::GetSpeedX/Y/Z`, and `CVehicle::SetEngineOn` as an `if`/`else`.

## Learned

- The inline `CVehicle::SetEngineOn` is `if (bValue && !bEngineBroken) bEngineOn = true; else bEngineOn = false;`
  (`docs/symptoms/bitfield-set-from-condition-select.md`).
- `CRestart`'s two closest-point searches start from different distances: 10000000 for hospitals, 99999.9 for
  police stations.
- `record.cpp`'s searches over the 16 playback slots come in three shapes, each with its own code: the work inside
  the loop with a `return` (`StopPlaybackRecordedCar`, `SetPlaybackSpeed`); a `break` followed by an unconditional
  store, which writes past the slots when nothing is found (`PausePlaybackRecordedCar`,
  `ChangeCarPlaybackToUseAI`, `SkipForwardInRecording`); and a `break` followed by `if (C < 16)`
  (`SkipToEndAndStopPlaybackRecordedCar`, `docs/symptoms/search-loop-then-test-index.md`).
- `IsPlaybackPausedForCar` always returns false: its search has no effect and was optimised away.

## Next

- The three `record.cpp` functions in `wip/`.
