# 2026-11-02: zlib linked from source (#1365)

## Done

- `make` builds zlib 1.1.3's 14 units from `thirdparty/zlib-1.1.3/` instead of the original's pieces: compiled with
  `tools/cc.sh --lib --c` (and `-w`), grafted with `tools/graft.py` like decompiled units; the library is still
  identical to the original, also from a clean build (`make clean && make`).
- New `config/thirdparty.csv` (`source,path,flags`) maps third-party units to their vendored files;
  `tools/configure.py` reads it and gives these units the mode "thirdparty". The Makefile regenerates
  `build/units.mk` when it or the files under `thirdparty/` change. `make diff` (and the funcdiff after a failed
  compare) covers them: all 75 zlib functions match.
- `make report`: no change to the totals (zlib is in the `thirdparty` area, which `tools/report.py` leaves out).
- Docs: `docs/third-party.md#linked-from-source`, `docs/source-layout.md#the-build`, `CLAUDE.md`.

## Decided

- **The mapping lives in its own file, `config/thirdparty.csv`**, not in `config/units.csv` (generated from the
  binary by `tools/units.py`; which upstream copy builds a unit is our choice, not a fact of the binary) and not as a
  path convention (libjpeg's units are `Code/jpeg/JCAPISTD.C` but its files `jpeg-6b/jcapistd.c`; libpng's
  directory is `lpng1012/` for 1.6.34; OpenAL and mpg123 are unity builds through `Code/Android/*.c`).
  Directory rows map a library (file names matched ignoring case, as on the original's Windows host), file rows
  map one file; `flags` adds include directories or defines per row.
- Only `thirdparty`-area units are looked up, so mapped units can't count in progress. A unit with a source under
  both `src/` and `thirdparty/` stops the configure step; one whose file isn't found stays its piece.
- `tools/verify-thirdparty.sh` stays: it diffs each library on its own, also libraries that aren't linked yet.

## Next

- libjpeg (#1366): a `Code/jpeg/,jpeg-6b/` row (the game's `Code/jpeg/jpeg.cpp` isn't in the `thirdparty` area, so it
  stays in `src/`). `Code/jpeg/` has 46 library units but `thirdparty/jpeg-6b/` the 37 sources with code; the other 9
  (`JCPHUFF`, `JDMERGE`, `JFDCTFST`, ...: 0 bytes of code, DWARF only) stay pieces unless they're vendored too
  (their pieces' debug info then has to come out the same through the graft), and 3 functions don't match yet
  (`jpeg_std_error`, `encode_mcu_huff`, `start_pass_huff`), so their units have to wait or the row has to list only
  the matching files. Its row needs `--c++`, which `units.csv`'s language column already gives.
- libpng (#1367) will need zlib's headers: `-Ithirdparty/zlib-1.1.3` in its row's flags.
