# libmpg123 1.13.3 (vendored, with the game's configuration and changes)

Built into the original as one unit, `Code/Android/MPG123.c`, which includes the library's sources from
`C:/Projects/OSWrapper/MPG123/mpg123-1.13.3/src/libmpg123/`, configured by the game's
`C:/Projects/OSWrapper/MPG123/mpg123/Mobile/`. Not decompiled or counted: `make` links it from here
(`config/thirdparty.csv`, compiled with `-Ithirdparty/mpg123-1.13.3/Mobile -ffinite-math-only`) and
`tools/verify-thirdparty.sh` diffs it (272/272 functions match). See `docs/third-party.md#mpg123-1133-configuration`.

- **Upstream:** <https://downloads.sourceforge.net/project/mpg123/mpg123/1.13.3/mpg123-1.13.3.tar.bz2>
  (the same file as mpg123.de/download/), sha256 `6d7b3394e837b1c79854efe64ec2800f88d115d108ec53c3fa384182cc1d9a27`;
  `layer3.c` from <https://downloads.sourceforge.net/project/mpg123/mpg123/1.25.3/mpg123-1.25.3.tar.bz2>,
  sha256 `c24848dd1fcaf6900a2b1f5549996904f75fe6e05de982da655f8c626b375644`.
- **Ours, not upstream's:**
  - `MPG123.c`: our reconstruction of the game's unity file (the DWARF has only its name and the files it includes).
    It includes the 24 sources in alphabetical order, which gives the original's function order, and sets `__FILE__`
    to the original's include path before each, for the error messages.
  - `Mobile/config.h` and `Mobile/mpg123.h`: our reconstruction of the game's configuration directory, after
    upstream's `ports/MSVC++/config.h` and `mpg123.h` (which includes the configure template `mpg123.h.in` itself).
    `Mobile/mpg123.h.in` is upstream's, unmodified (the original's DWARF has it in `Mobile/`, line for line
    upstream's). Game code (`src/Code/Audio/AEMP3Decoder.h`) includes `Mobile/mpg123.h`.
- **The game's changes,** applied to the files here:
  - `layer3.c` is mpg123 **1.25.3**'s (1.25.3 to 1.25.6 have the same file), not 1.13.3's: every function's and
    table's line in the original's DWARF is that file's (`pretab_choice` at 690, `do_layer3` at 1941, ...), and
    the code matches. Unmodified.
  - `compat.c` (+2 lines before `safe_realloc`), `index.c` (+4 before `fi_next`), `readers.c` (+4 before
    `posix_read`), `icy2utf8.c` (+4 before `is_utf8`) and `frame.c` (1 line fewer before `align_the_pointer`):
    the original's line table is shifted from there on, with no change to the code. What those lines were is
    unknown; ours are comments (and a removed blank line) that keep the line numbers, which the error messages'
    `__LINE__` arguments use. The diffs are `../patches/mpg123-1.13.3/<file>.patch`.
- **Taken:** the 24 sources the unity file includes, the 24 headers they include, `COPYING` and `AUTHORS` (the
  licence: LGPL 2.1).
- **Left out:** the other library sources (assembly and CPU-specific decoders `*_neon.S`, `*_sse.S`, `synth_arm.S`,
  `dct64_altivec.c`, ...; `dither.c`, `lfs_alias.c`, `lfs_wrap.c`, `testcpu.c`) and the headers only they use, the
  `mpg123` player (`src/*.c`, `src/output/`), the build scripts (`configure`, `Makefile.*`, `*.sh`, `config.h.in`),
  `ports/`, `doc/`, `man1/` and the other documentation.
- **Licence:** GNU LGPL 2.1 (`COPYING`), "copyright 1995-2010 by the mpg123 project" (`AUTHORS`).

`tools/vendor-thirdparty.sh` re-creates this directory from the two tarballs, our files and the patches, and diffs it.
