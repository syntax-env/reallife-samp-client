# 2026-11-02: libjpeg linked from source (#1366)

## Done

- libjpeg 6b matches 189/189 functions (`tools/verify-thirdparty.sh`; was 186/189). The last three needed:
  - `encode_mcu_huff` and `start_pass_huff` (`jchuff.c`): an empty `INLINE` (now in our `jconfig.h`). Stock
    `jmorecfg.h` makes it `__inline__` because clang defines `__GNUC__`; on `emit_bits` that kept everything inlined
    but gave `encode_mcu_huff` other registers and 8 more bytes. `start_pass_huff` only differed by the PC-relative
    offset of the function after `encode_mcu_huff`.
  - `jpeg_std_error` (`jerror.c`): a game change. The message table is `{ "No errors", NULL }` and
    `last_jpeg_message` is 1. Recorded as `thirdparty/patches/jpeg-6b/jerror.c.patch`.
- Linking it from source turned up a fourth difference that funcdiff can't see: the game's `jmemnobs.c` calls
  `CMemoryMgr::Malloc`/`CMemoryMgr::Free`, not `malloc`/`free`. Funcdiff ignores relocated bytes, so only `make`'s
  compare (10 bytes in `.text`) showed it. Recorded as `thirdparty/patches/jpeg-6b/jmemnobs.c.patch`.
- `config/thirdparty.csv` has `Code/jpeg/,jpeg-6b/,`: all 46 libjpeg units build from `thirdparty/jpeg-6b/`. The
  10 units with no code (`jcphuff.c`, `jdphuff.c`, `jdmerge.c`, `jquant1.c`, `jquant2.c`, `jfdctint.c`,
  `jfdctfst.c`, `jidctint.c`, `jidctfst.c`, `jidctred.c`) are now vendored too, unmodified. They compile to empty
  objects and get their debug info from the pieces through the graft. `make` and `make clean && make` are
  identical, and the `make report` totals haven't changed. `tools/vendor-thirdparty.sh` takes the 10 files and applies
  the two new patches. `tools/verify-thirdparty.sh` compiles them as well.
- Docs: `docs/third-party.md` (configuration, the game's changes, status, linked from source, vendored copies),
  `thirdparty/jpeg-6b/VENDOR.md`, `CLAUDE.md`, `docs/roadmap.md`, `docs/toolchain.md`, `docs/source-layout.md`.

## Learned

- **`tools/lines.py` against the original locates source edits.** Every function in an edited file starts at
  upstream's line plus a fixed offset from the edit onwards. In `jerror.c` that was +4 after the table and +4 more
  after `last_jpeg_message`, so the patch keeps upstream's lines under `#if 0` and puts the game's under `#else`. Our
  line table now matches the original's line for line, but whether the original was written that way is unconfirmed.
  `jmemnobs.c` is 5 lines shorter before `jpeg_get_small`. The DWARF has nothing on how `CMemoryMgr` was declared
  (no game include directory, no type), so the one-line class declaration we use is a guess that only keeps the
  line numbers.
- **A matching funcdiff doesn't mean the calls match.** Funcdiff and `verify-thirdparty.sh` leave out the bytes that
  relocations fill in. A third-party library is only confirmed once `make` links it from source and the result is
  identical, or once its relocation targets have been compared with the pieces' (`readelf -rW`).
- Clang writes `DW_AT_inline` as `DW_INL_inlined` whether or not the function was declared `inline`, so the DWARF
  can't tell `INLINE` apart from nothing. Building with each choice is the only test.

## Next

- libpng (#1367): its row needs `-Ithirdparty/zlib-1.1.3`. Check the relocation targets as well as funcdiff. The
  pieces call `malloc`/`free`/`calloc`/`fopen`/`fread`/`fprintf` (counted together with zlib's), which suggests no
  game allocator there, but only `make` will confirm it.
