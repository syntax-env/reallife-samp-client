# 2026-11-03: RealTimeShadow.cpp's bone tags (#314)

**Done**

- `CRealTimeShadow`'s gun-clump bone, 24 or 3 with the parachute, is now `BONETAG_R_HAND` / `BONETAG_SPINE1`. The
  enum is the one #1446 added to `AnimManagerData.h`.
- Checks: `make` is identical, and the format check passes.

**Learned**

- Nothing else in the chunk has a DWARF name:
  - `rubbish.cpp` has no literals left.
  - `skidmarks.cpp`'s `Status` is a plain `UInt8` in the DWARF, so the 2 stays a number.
  - The rest are vertex/index counts, colours and raster sizes.
