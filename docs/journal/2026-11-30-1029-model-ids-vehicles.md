# 2026-11-30: model IDs by name in Code/Vehicles (#2817)

## Done

- Replaced the literal model IDs in Code/Vehicles (Automobile, Bike, Bmx, Floater, Heli, MonsterTruck, Planes, Trailer, Vehicle, WaterLevel, boat, cargen, door, train) with `ModelIds.h`'s `MODEL_*` names: 469 lines over 14
  files, each including `ModelIds.h`. Only unambiguous model-ID sites: comparisons with a model index
  (`GetModelIndex()`, `m_nModelIndex`, `nModelIndex`...), model-taking calls (`CStreaming::RequestModel`,
  `HasModelLoaded`, `CModelInfo::GetModelInfo`...) and the case labels of switches on a model index.
- `make` and `make ARCH=arm64` identical; `tools/format.sh --check` clean; `tools/cuenums.py --brief` shows
  nothing only in ours (the names are macros, which leave no DWARF).

## Learned

- Strict range bounds (`< N`, `> N`) stay numbers unless they name a model's own ID: `< 320` would read as
  model 320's name. `>= MODEL_X && <= MODEL_Y` names a range by its first and last models.
