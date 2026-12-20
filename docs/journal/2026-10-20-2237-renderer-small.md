# 2026-10-21 02:15 — Code/Renderer Draw, credits, CustomCarPlateMgr

## Done

- From source (chunk #69): `Code/Renderer/Draw.cpp`, `credits.cpp` and `CustomCarPlateMgr.cpp`, all functions
  matching. Headers: `credits.h` (with its inline `AreCreditsDone` and `Init`) and `CustomCarPlateMgr.h`.
- `RwRasterGetStride` in `baraster.h`.

## Learned

- `getCharPXPY` is a switch that clang turns into two lookup tables: the table's range starts at the lowest case, so
  `' '` must be its own case even though it gives the default's values; and the caller adds `pCharset + PY + PX` as
  pointer arithmetic (indexing with `PY + PX` lets clang prove the bits disjoint and use `orr`).
- `LoadPlatecharsetDat` reads the tokens with a `do`/`while` (the switch runs before the first `NULL` test).
- `funcdiff` can't see a call to the wrong function (`docs/symptoms/wrong-callee-masked.md`): `Shutdown` calls
  `CTxdStore::RemoveTxd`.

## Next

- `CustomRoadsignMgr.cpp` and `Coronas.cpp`, the rest of chunk #69.
