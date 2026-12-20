# 2026-11-02: libpng linked from source (#1367)

## Done

- Vendored libpng 1.6.34 into `thirdparty/libpng-1.6.34/` (`libpng-1.6.34.tar.gz` from download.sourceforge.net,
  sha256 `574623a4901a9969080ab4a2df9437026c8a87150dfd5c235e28c94b212964a7`): the 15 sources the original has, the
  headers they include, `LICENSE`, and the tarball's `scripts/pnglibconf.h.prebuilt` as `pnglibconf.h`. No patches.
  `tools/vendor-thirdparty.sh` fetches, checks and diffs it; `thirdparty/libpng-1.6.34/VENDOR.md`.
- All 438 functions match (`tools/verify-thirdparty.sh` now builds libpng too), and `config/thirdparty.csv` has
  `RWMBR/SDK/tool/png/lpng1012/,libpng-1.6.34/,-Ithirdparty/zlib-1.1.3 -ffinite-math-only -DPNG_ARM_NEON_OPT=0`:
  `make` builds all 15 units from source and stays identical (also after `make clean`).
- Docs: `docs/third-party.md` (new "libpng 1.6.34 configuration", status, linked from source, vendored copies),
  `docs/toolchain.md` (`-ffinite-math-only`, API 24, `-fno-math-errno` rows), `CLAUDE.md`, `docs/roadmap.md`,
  `docs/source-layout.md`.

## Learned

- **The prebuilt `pnglibconf.h` is the original's configuration**, as far as code shows: with it the compiled
  objects define exactly the original's 438 function symbols (static ones too, from `.symtab`). Comparing symbol sets
  first is a quick way to settle a library's feature switches.
- **libpng was built with `-ffinite-math-only`**, unlike libjpeg: 16 float functions (`png_fixed`, `png_muldiv`,
  `png_colorspace_*`, ...) only match with it (`it ge` vs NaN-aware `it pl`). `-fno-honor-nans` is the same;
  `-fno-honor-infinities` alone isn't. It sits under `RWMBR/SDK`, so it probably got RenderWare's flags; zlib, also
  there, has no floating point to tell (unconfirmed).
- **NEON:** `-mfpu=neon` makes `pngpriv.h` enable `PNG_ARM_NEON_OPT`, and `png_read_filter_row` then calls
  `png_init_filter_functions_neon` (a missing symbol, so the symbol-set check didn't catch it; funcdiff did).
  `-DPNG_ARM_NEON_OPT=0` matches. `PNG_ALIGNED_MEMORY_SUPPORTED` stays on (`png_read_start_row` needs it).
- `-fmath-errno` gives the same code (libpng's `floor`/`frexp`/`modf`/`pow` calls aren't affected), so the libraries'
  `-fno-math-errno` is still unconfirmed. API 21's headers break `png_warning` (`__sF` vs `stderr`), so libpng used
  API 23+ headers too.
- **No game changes:** declaration lines of every function and variable and all 15 line tables (compared row by row
  against the pieces' `.debug_line`, `llvm-dwarfdump --debug-line`, addresses stripped) equal upstream's. That's a
  quicker check than `tools/lines.py` function by function when a library is expected to be unmodified.

## Next

- mpg123 (#1368) and OpenAL Soft (#1369): unity builds through `Code/Android/*.c` (file rows). Compare the symbol sets
  first, try both `--lib` and `-ffinite-math-only`, and check the line tables against the pieces as above. OpenAL and
  mpg123 call libm, so they may finally settle `-fno-math-errno` for the libraries.
