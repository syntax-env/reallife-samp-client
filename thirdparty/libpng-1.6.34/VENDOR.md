# libpng 1.6.34 (vendored, unmodified)

Built into the original as `RWMBR/SDK/tool/png/lpng1012/` (the directory keeps the name of the old 1.0.12 copy).
Not decompiled or counted: `tools/verify-thirdparty.sh` builds these files with the original flags and diffs them
(438/438 functions match), and `make` links them (`config/thirdparty.csv`). See
`docs/third-party.md#libpng-1634-configuration`.

- **Upstream:** <https://download.sourceforge.net/libpng/libpng-1.6.34.tar.gz> (also
  <https://sourceforge.net/projects/libpng/files/libpng16/older-releases/1.6.34/>),
  sha256 `574623a4901a9969080ab4a2df9437026c8a87150dfd5c235e28c94b212964a7`.
- **Our changes:** none. `pnglibconf.h` is the tarball's `scripts/pnglibconf.h.prebuilt` (libpng's build normally
  makes it), unchanged: the original has exactly the 438 functions it gives. The rest of the configuration is in the
  `config/thirdparty.csv` row's flags: zlib's headers (`-Ithirdparty/zlib-1.1.3`), `-DPNG_ARM_NEON_OPT=0` (no NEON
  filter code) and `-ffinite-math-only` (the game's flags, unlike the other libraries).
- **Taken:** the 15 library sources the original's DWARF has (`png.c`, `pngerror.c`, `pngget.c`, `pngmem.c`,
  `pngpread.c`, `pngread.c`, `pngrio.c`, `pngrtran.c`, `pngrutil.c`, `pngset.c`, `pngtrans.c`, `pngwio.c`,
  `pngwrite.c`, `pngwtran.c`, `pngwutil.c`), the headers they include (`png.h`, `pngconf.h`, `pngdebug.h`,
  `pnginfo.h`, `pngpriv.h`, `pngstruct.h`, `pnglibconf.h`) and `LICENSE`.
- **Left out:** the optimised filter code (`arm/`, `intel/`, `mips/`, `powerpc/`), `pngtest.c`, `example.c`,
  `contrib/`, `projects/`, `tests/`, the build scripts and makefiles (`configure`, `CMakeLists.txt`, `scripts/`
  except `pnglibconf.h.prebuilt`, ...) and the other documentation.
- **Licence:** the libpng licence (`LICENSE`).

`tools/vendor-thirdparty.sh` re-creates this directory from the tarball and diffs it.
