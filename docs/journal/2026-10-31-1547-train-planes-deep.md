# 2026-10-31: train and Planes deep dive (chunks #189, #191)

**Done:**
- `wip/Code/Vehicles/train.cpp` 43/53 to 46/53: `FindMaximumSpeedToStopAtStations` (the ±40 offset is an if/else on
  `bDirection` at lines 1802-1809, not a select) and both `CTrain` constructors (`SetUsesCollision(true)` at line
  183, after `LinearSpeed`, not after `m_pRandomPedForTrain`) match.
- `ReadAndInterpretTrackFile` 0.968 to 0.991 (one cbz left), `CreateMissionTrain` closer (0.686 to 0.731),
  `FindPositionOnTrackFromCoors` per the line table (same size as before); each draft's first comment says what's
  left.
- `wip/Code/Vehicles/Planes.cpp` stays 34/38; `ProcessControlInputs` from 16 bytes longer to the same size (0.984).
- `CColTriangle::CalculateLighting` returns `fDay * (1.0f - dnBalance) + fNight * dnBalance` (ColTriangle.h line 71's
  columns 14/22/35/44); `make` stays identical (Vehicle, Object, CutsceneObject, BulletInfo use it).

**Learned:**
- The DWARF's local list keeps solving loops: `ReadAndInterpretTrackFile`'s second loop counts with `C` (its location
  list is the counter's, and `for (C = 0; C < *pNumTrackNodes` puts `*pNumTrackNodes` at column 18), and `Int32 Node,
  NumStations` (that order) gives the first loop's registers.
- `CreateMissionTrain`: a `while` over the const `TrainConfigs` table loses its entry test
  (docs/symptoms/while-over-a-const-table-looks-like-do-while.md).
- Lines whose instructions all have one column are macros: `MIN`/`MAX` in `ProcessControlInputs` (408, 409) and
  `ProcessFlyingCarStuff` (642), and line 430/433's yaw smoothing (unknown macro). `MAX(x, 0.0f)` on lines 549/558
  gives a compare and select where the original has `vmax` (which `CMaths::Max` gives), so that macro isn't the
  plain `MAX`.
- A single merged 32-bit store of four bytes with one column at the first `=` and no loop counter in the DWARF is a
  chained assignment (`Damage.m_Wheel[0] = ... = Damage.m_Wheel[3] = 2;`).

**Next:** `ReadAndInterpretTrackFile`'s cbz (where Node's DBG_VALUE goes), `CreateMissionTrain`'s jump threading of
`pPreviousTrain == NULL`, `ProcessControlInputs`' yaw smoothing (both loads before the `== 539` branch),
`DoPlaneGenerationAndRemoval`'s timer calls (the DWARF has one at line 2105 and none in the case-0 early exit).
