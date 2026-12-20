# 2026-11-29: DWARF pass: types and consts in IOP, Pipes and two Vehicles units

**Done**
- `eecdstream_osw.cpp` (dwcmp `--types --scopes --loclists` 3 -> 0): the loop counters are `int32`.
- `VehicleAnimGroupData.cpp` (2 -> 1): in `CVehicleAnimGroup::GetGroup` the switch sets `compressedIndex` and
  `const int k` is the power of two (the names were the other way round).
- `PC_PlantsMgr.cpp` (10 functions flagged either way; the `consts:` differences gone): `const` on
  `_CalcLocTriArea`'s and `_ColEntityCache_Update`'s locals.
- `Transmission.cpp` (2 functions either way; the `consts:` differences gone): `FIRST_GEAR_EXTRA_VEL` and
  `MAX_SPEED_LIMIT_RANGE` are plain `float`s.
- Bytes identical on armv7 and arm64; rows unchanged.

**Left**
- `Transmission.cpp`: the original declares both floats later than their use and gives them no location (a
  `#define` used before them, perhaps: unconfirmed), and `CalculateDriveAcceleration`'s block with `fMult`,
  `fScale`, `fVal`.
- `PC_PlantsMgr.cpp`: location lists and `order:` in `Update`/`Shutdown`, two scopes.
