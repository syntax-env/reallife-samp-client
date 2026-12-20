# Code/Objects ProcObjects.cpp from source

## Done

- `ProcObjects.cpp` builds from source (#146): 21 of 22 functions match; `ProcSurfaceInfo_c::AddObject` is the same
  size and taken from the original (`config/nonmatching.csv`: the registers holding the scales differ).
- Headers: `ProcSurfaceInfo_c` and `ProcObjectMan_c` declared in full (with `ProcObjectMan_c` a friend of
  `ProcSurfaceInfo_c`; friends aren't in the DWARF), and `SurfaceInfos_c::GetSurfaceIdFromName` and `IsWater`.
- `tools/graft.py` kept dropping the unit's string section once `AddObject` came from the piece (the piece's code
  reaches the DebugLog message through an already-resolved offset); fixed in its own PR (#407).

## Learned

- `GetEntityFromPool`, `ReturnEntityToPool` and `LoadDataFile` sit after their first users in the original's
  `.text` although they're defined at the end of the file: a function's place follows its first mention in the TU
  (the module's function list), not its definition.
- `CEntity`'s flag 20 (`bUnderwater`) is set for objects on water surfaces, flag 26 (`bIsProcObject`) for every
  procedural object.
- New symptoms: `min-of-three-pointer-select`, `vector-copy-three-word-ldm`.

## Next

- `Object.cpp`, the last unit of #146.
