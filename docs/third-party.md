# Third-party code

`libGTASA.so` statically includes several third-party libraries. They were compiled from source with the rest of
the game, so they have DWARF compile units and debug info like the game code. Only 3 CRT stubs (`__on_dlclose`,
`__atexit_handler_wrapper`, `atexit`) have no compile unit.

**Policy:**

- Third-party code that we can get the source for is **not decompiled and not counted** in progress. We build it from
  upstream source instead. It still has to match, because a matching `libGTASA.so` needs it, so each library is
  verified against the original once (see [Verifying a library](#verifying-a-library)).
- The upstream sources the build uses, with our changes applied, and the toolchain binaries that aren't in the Nix
  shells are **committed under `thirdparty/`** (user decision, 2026-10-31): nothing is downloaded but the game
  ([Vendored copies](#vendored-copies)).
- Third-party code with **no available source** is decompiled and counted, like game code. RenderWare is counted as
  its own area.

Sizes are for the armv7 build, from `tools/cu_coverage.py`.

## Sourceable libraries: built from source, not counted

| Library | Version | Location in the original tree | Functions | Bytes | Source |
|---|---|---|---|---|---|
| OpenAL Soft | **1.15.1** + Apportable's Android AudioTrack backend | `C:/Projects/OSWrapper/OAL/Soft/`, built as one unit through `../Android/OpenALSoftInt.c` | 411 | 171,190 | [openal-soft 1.15.1](https://openal-soft.org/openal-releases/openal-soft-1.15.1.tar.bz2), plus `android.c`, `audiotrack.c`, `apportable_openal_funcs.h` from [apportable/openal-soft](https://github.com/apportable/openal-soft) |
| libpng | **1.6.34** | `../../RWMBR/SDK/tool/png/lpng1012/` (the directory still has the name of the old 1.0.12 copy) | 438 | 116,732 | [libpng 1.6.34](https://sourceforge.net/projects/libpng/files/libpng16/older-releases/1.6.34/) |
| zlib | **1.1.3** | `../../RWMBR/SDK/tool/png/zlib113/` | 75 | 26,556 | [zlib.net/fossils](https://zlib.net/fossils/) |
| mpg123 (libmpg123) | **1.13.3** | `C:/Projects/OSWrapper/MPG123/mpg123-1.13.3/`, built as one unit through `../Android/MPG123.c` | 272 | 103,826 | [mpg123 1.13.3](https://sourceforge.net/projects/mpg123/files/mpg123/1.13.3/) |
| IJG libjpeg | **6b** | `jpeg/` (uppercase 8.3 file names, compiled as C++) | 192 | 48,760 | [jpegsrc.v6b.tar.gz](https://www.ijg.org/files/jpegsrc.v6b.tar.gz) |
| NVIDIA Tegra samples helpers: math, DDS, images, shaders, log, threads | **SDK v10.10** + the game's changes | `C:/Projects/OSWrapper/OS_AND/BUILD/jnilibs/` `nv_math`, `nv_hhdds`, `nv_glesutil`, `nv_shader`, `nv_log`, `nv_thread` | 89 | 24,724 | NVIDIA Tegra Android Samples Pack `libs/jni/`, from the copy in [amitahire/Tegra_NDK_HeightMap](https://github.com/amitahire/Tegra_NDK_HeightMap/tree/726c7809998e441aa0e0900b7520ce9fc73008ac/RollingWave3/libs/jni) (see [NVIDIA Tegra helpers](#nvidia-tegra-helpers)) |
| **Total** | | | **1,477** | **491,788** | |

### Version evidence

- **OpenAL Soft 1.15.1:** the binary contains `1.1 ALSOFT 1.15.1`, the string `alGetString(AL_VERSION)` returns.
  Every OpenAL source file in the binary exists in the 1.15.1 release except three: `android.c` and `audiotrack.c`
  (Apportable's AudioTrack backend, which Apportable's own fork has, but on top of the older 1.12.854) and
  `alConfigMob.c` (no public source, see below). So it's **upstream 1.15.1 with Apportable's backend added**, not
  Apportable's fork.
- **libpng 1.6.34:** `libpng version 1.6.34 - September 29, 2017` string, and 1.6-only functions such as
  `png_colorspace_*` are present.
- **zlib 1.1.3:** `deflate 1.1.3` / `inflate 1.1.3` copyright strings, and the old `inflate_blocks` / `inflate_codes`
  internals that zlib 1.2 removed.
- **mpg123 1.13.3:** the version is in the source path, and every file but one is 1.13.3's (1.13.4 already changes
  `parse.c`'s `read_frame`, a line the original's line table doesn't have). The exception, `layer3.c`, is **1.25.3**'s (the same file as
  1.25.4 to 1.25.6): the DWARF's line for each of its functions and tables is that file's (`pretab_choice` at 690,
  which no 1.13 has), and its code matches ([configuration](#mpg123-1133-configuration)).
- **libjpeg 6b:** the `jpeg_compress_struct` layout is pre-v7 (has `script_space`, lacks v7's `scale_num`,
  `jpeg_width`, ...). It has `jpeg_write_m_header` and `jpeg_write_m_byte`, which 6a doesn't, and every libjpeg function
  in the binary exists in 6b. (Version 6 itself is no longer downloadable, but it predates 6a.)
- **NVIDIA helpers, SDK v10.10:** the files say `SDK Version: v10.10`, and with the changes below all 84 functions of
  `nv_glesutil`, `nv_hhdds`, `nv_log`, `nv_math` and `nv_shader` are identical to the original's. `nv_thread`'s
  `__sleep` is v10.10's retry loop (its locals, `ret`, `i`, `req_tmp`, `rem_tmp` and the inner `ret`, are in the
  DWARF); the older packs' was recursive. The DWARF's file table also has v10.10's include paths
  (`nv_glesutil/../nv_hhdds/nv_hhdds_internal.h`).

### Build notes

- **Unity builds:** OpenAL Soft and mpg123 are built through a single `.c` file in `../Android/` that `#include`s all
  the library sources. We should do the same, because it affects inlining and function order.
- **libjpeg configuration:** see [libjpeg 6b configuration](#libjpeg-6b-configuration) below. The `.C` files were
  compiled as C++, so their symbols are C++-mangled.
- **mpg123 configuration:** see [mpg123 1.13.3 configuration](#mpg123-1133-configuration) below.
- **OpenAL Soft is built from source** since 2026-11-02, see [OpenAL Soft](#openal-soft) below.
- **Headers game code includes:** mpg123's real header since 2026-11-02: `src/Code/Audio/AEMP3Decoder.h` includes
  `thirdparty/mpg123-1.13.3/Mobile/mpg123.h` by a relative path (so the header check finds it too). OpenAL's is still a
  hand-written, partial copy at its original path, `src/OSWrapper/OAL/Soft/AL/al.h` (types and enums from the DWARF,
  constants and prototypes from OpenAL 1.1); now that the library builds from `thirdparty/`, the game's OpenAL users
  can include `thirdparty/openal-soft-1.15.1/include/AL/` the same way, in a pull request of its own after the one
  that vendored it (CI compiles a pull request's `src/` against `main`'s `thirdparty/`), and the copy goes.
- **Glue code isn't library code:** `jpeg/jpeg.cpp` (18 functions) and `RWMBR/SDK/tool/png/rtpng.cpp` (7 functions)
  are game and RenderWare code around the libraries, so they're decompiled and counted. `jpeg.cpp` (from source
  since 2026-10-19) includes libjpeg's own `jpeglib.h`, configured as below, from `thirdparty/jpeg-6b`
  (`tools/configure.py`'s `FLAGS`).
- **Mixed unity build:** the NVIDIA helpers are compiled into the OS wrapper's unity build
  (`../Android/OSWrapperInt.cpp`) together with War Drum's code. Functions are split by the source file they're
  declared in.
- **War Drum renamed the NVIDIA files:** the samples pack has `nv_file.c`, `nv_apk_file.c` and `nv_thread.c`; the game
  has `.cpp` versions, and `nv_apk_file` is in its own directory.

## Not sourceable: decompiled and counted

| Code | Area | Functions | Bytes | Why |
|---|---|---|---|---|
| RenderWare mobile (`../../RWMBR/SDK`, without libpng/zlib) | RenderWare | 1,905 | 355,236 | Proprietary (Criterion/EA), ported to OpenGL ES by War Drum. No legitimate source. [librw](https://github.com/aap/librw) is a useful open reimplementation for reference but won't match |
| War Drum OS wrapper (`OS_AND`, `OS_BASE`, `war_*`, Immersion glue) | Platform | 377 | 50,002 | Proprietary, no source |
| NVIDIA NvEvent framework: `nv_event`, `nv_syscaps`, `nv_util` | Platform | 47 | 17,770 | From an older samples pack (with `com.nvidia.devtech.NvEventQueueActivity` on the Java side). NVIDIA later rewrote NvEvent incompatibly, and no public copy of the old version was found. The copies on GitHub are in SA-MP mods built on this game, so they may be reconstructions |
| NVIDIA file helpers: `nv_file`, `nv_apk_file` | Platform | 22 | 2,016 | Modified by War Drum: `NvFIsApkFile` and `FindFileName` aren't in any public copy |
| OpenAL Soft `alConfigMob.c` | Platform | 13 | 708 | Custom configuration code, not in upstream or Apportable's fork |
| **Total** | | **2,364** | **425,732** | |

If a source turns up for any of these (for example the old NVIDIA pack), move it to the table above.

## NVIDIA Tegra helpers

`nv_glesutil/nv_images`, `nv_hhdds`, `nv_log`, `nv_math` (`nv_math`, `nv_matrix`, `nv_quat`) and `nv_shader` are
built from the samples pack's files; `nv_thread` is decompiled (below).

- **Source:** NVIDIA no longer offers the samples pack. The 17 files the unit includes are from the copy of its
  `libs/jni` in a student project, [amitahire/Tegra_NDK_HeightMap](https://github.com/amitahire/Tegra_NDK_HeightMap)
  (commit `726c780`, each file checked against its sha256 in `tools/vendor-thirdparty.sh`), committed in
  `thirdparty/nvidia-tegra` with `thirdparty/patches/nvidia-tegra/oswrapper.patch` applied. No other copy of
  the pack's `libs/jni` was found; fatmingwang's engine repositories on GitHub have v10.10's `nv_hhdds`,
  `nv_images` and `nv_log`, edited and flattened into one directory.
- **How they're built:** in the OS wrapper's unity build (`Code/Android/OSWrapperInt.cpp`), each file's placeholder
  at its original path (`OSWrapper/OS_AND/BUILD/jnilibs/nv_math/nv_matrix.cpp`) includes the pack's file
  (`#include <nvidia-tegra/nv_math/nv_matrix.cpp>`). `tools/configure.py` gives the unit the original's include path
  `OS_AND/BUILD/jnilibs` (`src/OSWrapper/OS_AND/BUILD/jnilibs`, War Drum's headers, first: the pack's files include
  `<nv_file/nv_file.h>`, and the game's is War Drum's), then `thirdparty/nvidia-tegra` (the pack's own headers)
  and `thirdparty`, and `-DNDEBUG`: the original's helpers have no `assert` calls left (`NvInvMatf`,
  `NvMultMatf`).
- **The game's changes** (`thirdparty/patches/nvidia-tegra/oswrapper.patch`, each from the original's code):
  - War Drum's `NvFOpen(prefix, path, userOnly, checkAPK)`: `nv_hhdds.cpp` and `nv_shader.cpp` call it with
    `("", path, false, true)`.
  - `nv_shader_init()` takes nothing and is empty. `NVEventAppInit` (`ANDMain.cpp`) calls it before `NvUtilInit`,
    which puts it where the original has it (clang creates a function where it's first used).
  - No `extern "C"` in `nv_hhdds.h`, `nv_log.h`, `nv_log.cpp`: all their names are C++ names. (The pack's
    `nv_file.c`, `nv_apk_file.c` and `nv_thread.c` became `.cpp` files too, and theirs are C++ names as well.)
  - `NvMultRotRadMatf` writes its result directly. The pack's version ends by copying an uninitialised temporary over
    it (its quaternion's `r` shadows the matrix `r`); the original has no copy, and its DWARF puts the function's
    local `r` 3 lines closer to the function's start than the pack's source does. Whether NVIDIA or War Drum fixed it
    is unknown.
  - The mirror's own changes to `nv_shader.cpp` undone: `nv_load_program` logs the vertex shader too and binds no
    attribute names (`position`, `colour`, ...: the student project's), and `nv_load_program_from_strings` isn't
    there. The original has none of them.
- **`nv_thread.cpp` is decompiled** (`src/OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/`): the pack's `nv_thread.c` is C
  (JNI calls through `(*vm)->`), and War Drum rewrote it as C++, with the `OSWrapper` log tag and thread naming in
  `NVThreadSpawnProc`. Its `__sleep` is the pack's. `NVThreadGetCurrentJNIEnv` doesn't match (its literal pool is in
  another order) and is taken from the original (`config/nonmatching.csv`).
- **C++14:** four `new[]` calls in `nv_hhdds.cpp` take an `int` count, and only `-std=gnu++14` (not `gnu++11`)
  leaves out clang's negative-count check the original doesn't have (`docs/toolchain.md`).
- **Not in `tools/verify-thirdparty.sh`:** the helpers only build inside the unity build, with War Drum's `nv_file`
  inlined into them, so they're checked with it (the unit builds from `src/`: `make`, `tools/funcdiff.py` on the
  compiled unit).

## libjpeg 6b configuration

Recovered by building with every combination of the `jmorecfg.h` switches and keeping whatever matched more code
(the source files with no code in the binary gave the starting point). With these settings (and `__ANDROID_API__=24`, see [toolchain.md](toolchain.md#confirmed)) and
the game's changes below, all 189 functions match, and `make` links the library from source.

`jconfig.h` (ours: 6b's `configure` makes one; committed in `thirdparty/jpeg-6b/`):

```c
#define HAVE_PROTOTYPES
#define HAVE_UNSIGNED_CHAR
#define HAVE_UNSIGNED_SHORT
#define HAVE_STDDEF_H
#define HAVE_STDLIB_H
#define HAVE_BOOLEAN
typedef unsigned char boolean;  /* stock 6b uses int; the original structs have 1-byte booleans */
#define INLINE                  /* empty; jmorecfg.h would make it __inline__ (clang defines __GNUC__) */
```

`INLINE` is only used on `jchuff.c`'s `emit_bits`. With `__inline__` clang still inlines it everywhere, but
`encode_mcu_huff` (where it's inlined through `encode_one_block` eight times) comes out 8 bytes longer, with other
registers; `start_pass_huff` then differed too, by the PC-relative offset of `encode_mcu_huff`'s successor. Both
match with an empty `INLINE` (clang's `DW_AT_inline` is `DW_INL_inlined` either way, so the DWARF doesn't tell).

`jmorecfg.h` changes from stock 6b (applied in `thirdparty/jpeg-6b/`; the diff is
`thirdparty/patches/jpeg-6b/jmorecfg.h.patch`):

| Setting | Stock | Original |
|---|---|---|
| `INT32` | `long` | **`int`** (same size; shows in the mangled names of `jpeg_huff_decode` and `jpeg_fill_bit_buffer`) |
| `MAX_COMPONENTS` | 10 | **4** |
| `RGB_PIXELSIZE` | 3 | **4** (RGBA output) |
| `DCT_ISLOW_SUPPORTED`, `DCT_IFAST_SUPPORTED` | defined | **undefined** (float DCT only) |
| `C_MULTISCAN_FILES_SUPPORTED`, `C_PROGRESSIVE_SUPPORTED` | defined | **undefined** |
| `D_MULTISCAN_FILES_SUPPORTED`, `D_PROGRESSIVE_SUPPORTED` | defined | **undefined** |
| `INPUT_SMOOTHING_SUPPORTED` | defined | **undefined** |
| `SAVE_MARKERS_SUPPORTED` | defined | **undefined** |
| `IDCT_SCALING_SUPPORTED` | defined | **undefined** |
| `UPSAMPLE_MERGING_SUPPORTED` | defined | **undefined** |
| `QUANT_1PASS_SUPPORTED`, `QUANT_2PASS_SUPPORTED` | defined | **undefined** |
| `ENTROPY_OPT_SUPPORTED` | defined | defined |

`BLOCK_SMOOTHING_SUPPORTED` makes no difference, since it only matters for progressive JPEG.

Files compiled: all of 6b's library files, with `jmemnobs.c` the only memory manager. `jcphuff.c`, `jdphuff.c`,
`jdmerge.c`, `jquant1.c`, `jquant2.c`, `jfdctint.c`, `jfdctfst.c`, `jidctint.c`, `jidctfst.c` and `jidctred.c` are
compiled too (the original has their objects, with debug info only), but the switches above leave them empty.
(`output_message` matched once the headers were API 24's, where `stderr` is a symbol.)

The game's changes to libjpeg (diffs in `thirdparty/patches/jpeg-6b/`). The DWARF line table places them: each
file's functions sit at the upstream lines plus a constant offset from the change on.

- **`jerror.c`:** the message table is `{ "No errors", NULL }` (the table, `const char *const[2]`, is still
  declared at line 50, and the functions after it are 4 lines further down than upstream's), and
  `jpeg_std_error` sets `last_jpeg_message` to 1 instead of `JMSG_LASTMSGCODE - 1` (123), with 4 more lines there
  (its last statements are 8 lines down). `jerror.h` is stock: the other files' `ERREXIT` codes and the DWARF's
  `J_MESSAGE_CODE` (up to `JMSG_LASTMSGCODE` = 124) are upstream's. Ours keeps upstream's lines in `#if 0` with the
  game's in `#else`, which gives every line of the original's line table; that the original was spelled this way is
  unconfirmed.
- **`jmemnobs.c`:** `jpeg_get_small`/`jpeg_get_large` call `CMemoryMgr::Malloc(unsigned int)` and
  `jpeg_free_small`/`jpeg_free_large` `CMemoryMgr::Free(void *)` (the game's allocator), not `malloc`/`free`. Its
  functions are 5 lines earlier than upstream's. The DWARF has no trace of how `CMemoryMgr` was declared (no game
  include directory, no type): ours is a one-line class declaration in place of upstream's `#ifndef HAVE_STDLIB_H`
  block, which keeps the line numbers (unconfirmed). `tools/funcdiff.py` (and so `tools/verify-thirdparty.sh`)
  can't see this one, since it ignores the bytes relocations fill in; `make`'s compare of the linked library did.

## libpng 1.6.34 configuration

Upstream 1.6.34, **unmodified**: all 438 functions match and `make` links the library from source
(`thirdparty/libpng-1.6.34/`). The configuration:

- **`pnglibconf.h` is the tarball's `scripts/pnglibconf.h.prebuilt`**, unchanged (libpng's build normally makes the
  file). It gives exactly the original's 438 functions, static ones included: the symbol sets are the same, so no
  `PNG_*_SUPPORTED` option differs in a way that adds or removes a function. `PNG_ALIGNED_MEMORY_SUPPORTED` is on
  (`png_read_start_row`'s buffer alignment matches with it).
- **`-DPNG_ARM_NEON_OPT=0`:** with `-mfpu=neon` (so `__ARM_NEON`) and aligned memory, `pngpriv.h` turns the NEON
  filters on, and `png_read_filter_row` then calls `png_init_filter_functions_neon` (`arm/`), which the original
  doesn't have: its `png_init_filter_functions` is inlined with no such call. Whether the original passed the
  define or its own `pnglibconf.h` set it can't be told apart (unconfirmed; libpng documents the define).
- **`-ffinite-math-only`, the game's flag** (`-fno-honor-nans` gives the same code), unlike libjpeg: without it 16
  floating-point functions differ (`png_fixed`, `png_muldiv`, `png_reciprocal`, `png_colorspace_*`,
  `png_build_gamma_table`, ...: NaN-aware `it pl` where the original has `it ge`). The library sits under
  `RWMBR/SDK`, which is built with RenderWare's flags; zlib next to it has no floating point to tell.
  `-fno-honor-infinities` alone doesn't match.
- **`-fno-math-errno` is still unconfirmed:** libpng calls `floor`, `frexp`, `modf` and `pow`, but the code is the
  same with `-fmath-errno`.
- **API 24's headers:** with API 21's, `png_warning`'s default handler (`fprintf(stderr, ...)`, `stderr` as
  `__sF[2]`) is 4 bytes longer, as libjpeg's `output_message` was.
- zlib's headers come from `thirdparty/zlib-1.1.3` (`-Ithirdparty/zlib-1.1.3`), as the original's line tables say
  (`../../RWMBR/SDK/tool/png/zlib113`).

No game changes: every function's and variable's declaration line, and all 15 files' line tables (lines and
columns, row by row), are the same as upstream's.

## mpg123 1.13.3 configuration

The original builds libmpg123 as one C unit, `Code/Android/MPG123.c` (compile directory `Code/AndNSight`), with two
include directories the DWARF names: `C:/Projects/OSWrapper` (the sources are included as
`MPG123/mpg123-1.13.3/src/libmpg123/<file>.c`) and `C:/Projects/OSWrapper/MPG123/mpg123/Mobile` (the game's
configuration). All 272 functions match, and `make` links it from `thirdparty/mpg123-1.13.3/`.

- **The unity file** (`thirdparty/mpg123-1.13.3/MPG123.c`, ours): the DWARF has its file table (24 sources and the
  headers with declarations) but not the file. It includes `compat.c`, `dct64.c`, `equalizer.c`, `feature.c`,
  `format.c`, `frame.c`, `icy.c`, `icy2utf8.c`, `id3.c`, `index.c`, `layer1.c`, `layer2.c`, `layer3.c`,
  `libmpg123.c`, `ntom.c`, `optimize.c`, `parse.c`, `readers.c`, `stringbuf.c`, `synth.c`, `synth_8bit.c`,
  `synth_real.c`, `synth_s32.c`, `tabinit.c`: alphabetical, which reproduces the original's function order (clang
  places a function where it's first defined or referenced, statics after; the first non-static function of each file
  appears in this order). `dither.c` (only with `OPT_DITHER`), `lfs_alias.c`, `lfs_wrap.c` and the CPU-specific
  decoders aren't included (the original has nothing of theirs). Our file table comes out the same as the
  original's, file for file.
- **`__FILE__`:** the error and warning messages are compiled in (`NO_ERROR` and `NO_WARNING` undefined) and carry
  `__FILE__`: `[C:/Projects/OSWrapper\MPG123/mpg123-1.13.3/src/libmpg123/parse.c:%i] error: ...` (clang.exe joins the
  include directory and the name with a backslash). `MPG123.c` redefines `__FILE__` to that before each file, which
  gives the same strings with either clang.
- **`__LINE__`:** the messages pass `__LINE__`, so each file's line numbers are part of the code, and the game's
  line shifts below had to be reproduced (`tools/lines.py`, or pairing every function's line rows with ours).
- **arm64** (#1928): the same `config.h` (`OPT_GENERIC`, `real` as `double`) and flags match all 272 functions and
  give the original object's sections. The unit doesn't link only because ld tail-merged two of its strings into
  other objects' (`TLE` into FileLoader_overlay's `CJ_BEAR_BOTTLE`, `TEXT` into OpenAL Soft's
  `ALC_INVALID_CONTEXT`), whose pieces `tools/split64.py` leaves without mergeable string sections (journal
  `2026-11-04-1558-arm64-openal-mpg123.md`).
- **`Mobile/`** (ours, after upstream's `ports/MSVC++/`): `mpg123.h` defines `MPG123_NO_CONFIGURE` and includes the
  configure template `mpg123.h.in` (upstream's, unmodified: the DWARF's declarations in `Mobile/mpg123.h.in` are at
  upstream's lines), and `config.h` holds the settings. Game code includes `Mobile/mpg123.h`.
- **`config.h`**, from the original's code:
  - `real` is **`double`**: no `REAL_IS_FLOAT` (`mpg123_handle`'s layout: `hybrid_block` is 0x4800 bytes).
  - **`OPT_GENERIC`** only, no `OPT_MULTI` (`INT123_check_decoders` is empty; no NEON or ARM assembly synths).
  - `FRAME_INDEX`, `ACCURATE_ROUNDING` and `TIMEOUT_READ` undefined: `mpg123_feature`'s table has 0 for them (and 1
    for 8/16/32-bit output, ID3v2, layers 1-3, downsampling, NtoM and ICY: no `NO_*` switch is set). `GAPLESS`
    undefined (with it, 159/275 match).
  - `HAVE_STRERROR` defined, `HAVE_STRDUP` not: the library has `compat.c`'s `strdup` (exported from
    `libGTASA.so`) but no `strerror`.
  - The `HAVE_*_H` header switches are **unconfirmed**: none of them changes the code (bionic's headers include each
    other).
- **Flags:** the game's, not the libraries': **`-ffinite-math-only`** (254/272 without it: float compares such as
  `make_decode_tables`' `lastscale < 0` are `it lt` in the original, `it mi` without it) and `-fno-math-errno`
  (268/272 with `-fmath-errno`: `init_layer3`'s `sqrt` is a bare `vsqrt.f64`). See
  [toolchain.md](toolchain.md#compile-flags).

The game's changes (diffs in `thirdparty/patches/mpg123-1.13.3/`, except `layer3.c`):

- **`layer3.c` is mpg123 1.25.3's** (to 1.25.6's, the same file), unmodified, in the 1.13.3 library: every
  declaration line in the DWARF is that file's, and with it `INT123_init_layer3`, `INT123_do_layer3`,
  `III_dequantize_sample` and the rest match. It builds against 1.13.3's headers as it is. Why War Drum took it
  (layer 3 fixes from 2017?) is unknown.
- **Line shifts with no code:** `compat.c` has 2 more lines before `safe_realloc` than 1.13.3's, `index.c` 4 more
  before `fi_next`, `readers.c` 4 more before `posix_read`, `icy2utf8.c` 4 more before `is_utf8`, and `frame.c` one
  fewer before `align_the_pointer`; every line after is shifted by as much. What the lines were is unknown (the
  DWARF has nothing there); ours are comments, and a blank line removed from `frame.c`, which keep the line numbers.

## OpenAL Soft

Upstream 1.15.1 with Apportable's Android AudioTrack backend and the game's changes, built as the original's unity
build, plus War Drum's `alConfigMob.c`, decompiled. All 424 functions of `Code/Android/OpenALSoftInt.c` match and
`make` links the unit from source (`config/thirdparty.csv`); provenance and the list of changes are in
`thirdparty/openal-soft-1.15.1/VENDOR.md`, the diffs in `thirdparty/patches/openal-soft-1.15.1/`.

- **The wrapper** (`thirdparty/openal-soft-1.15.1/OpenALSoftInt.c`, ours, reconstructed): the original included the
  sources from a flattened copy, `C:/Projects/OSWrapper/OAL/Soft/` (the CU's file table: the sources there, the
  `OpenAL32/Include` headers in `Include/`, `include/AL` in `AL/`), with `C:/Projects/OSWrapper` on the include path
  (`#include "OAL/Soft/ALc.c"`; clang.exe joins the two with a backslash). The include order is the order of the
  functions in `.text`: clang creates a function where it is first defined or referenced, so the first function of a
  file that nothing referenced earlier places the file (`ReverbDestroy` after `alcModulator.c`'s functions puts
  `alcReverb.c` there, `FreeHrtfs` after `alConfigMob.c`'s puts `hrtf.c` after it). `mixer.c`'s place is a guess
  (nothing places it). The wrapper includes `mixer_inc.c` itself once more after `mixer_c.c`, without `SUFFIX`,
  which gives the original's `MixDirect_Hrtf_SUFFIX` (the file table has `mixer_inc.c` twice).
- **`__FILE__`:** three files' asserts survive (`alAuxEffectSlot.c`, `mixer_c.c`, `helpers.c`'s critical section
  helpers, inlined everywhere): `C:/Projects/OSWrapper\OAL/Soft/helpers.c`. The wrapper redefines `__FILE__` before
  each include, and their `__LINE__`s are upstream's (`alAuxEffectSlot.c` has one line less above its assert).
- **Configuration** (our `config.h`, with `-DANDROID` and `AL_ALEXT_PROTOTYPES`): default visibility (every function
  is in `.dynsym`); no `lrintf` (`fastf2i` is a plain conversion: `EchoDeviceUpdate`), no `dlfcn.h` (no
  `LoadLib`/`GetSymbol`), no SSE or Neon mixers, no `posix_memalign` (`al_malloc` aligns by hand); `fesetround`,
  `pthread_setschedparam`, GCC's constructor/destructor and format attributes; the OpenSL and AudioTrack backends.
- **Flags:** the game's `-ffinite-math-only` (268 functions match without it, 301 with it before the game's changes)
  and `-fno-math-errno` (321 of 424 with `-fmath-errno`): so OpenAL Soft, which calls libm (`powf`, `asinf`,
  `atan2f`, ...), was built with the game's flags, not the libraries' (`tools/cc.sh --lib` plus `-ffinite-math-only`
  in its row).
- **The game's changes** (each from the original's code; the DWARF's line numbers show where): the backend ported
  to 1.15.1, HRTF switchable at run time (`alcDeviceEnableHrtfMOB`, `AudioSetHRTF`, a device field
  `ex.HrtfEnabled` the mixers follow), OpenSL pausing (`PauseOpenSLES`), `alcGetDeviceReferenceCount`, the
  configuration read through `alConfigMob.c` instead of alsoftrc files, `al_print` to logcat, two renames for the
  unity build. Listed in `VENDOR.md`. Our patches put the code where it belongs but don't reproduce War Drum's line
  numbers (the graft takes the debug info from the piece, so they don't affect the build).
- **`alConfigMob.c`** (`src/OSWrapper/OAL/Soft/alConfigMob.c`, `Include/alConfigMob.h`; 13 functions, 708 bytes):
  the game passes its settings as a key/value list (`alSetConfigMOB`); `MOB_ConfigGetEnumByName` maps alsoftrc's
  block and key names to the keys. Decompiled from the binary, all 13 match; the wrapper includes it from `src/`
  (`-Isrc/OSWrapper`, `#include "OAL/Soft/alConfigMob.c"` as the original), and `tools/report.py` counts it
  (Platform, `OpenAL/alConfigMob.c`) because the unit is mapped in `config/thirdparty.csv`.
- **Commons:** `RTPrioLevel` and `DisabledEffects` are tentative definitions here as in the original, whose link
  resolved them to `libOpenAL32.so`'s (`tools/split.py`'s `PATCHED_LIBS`, `LATE_COMMONS`); the relink does the same
  with our object.
- **arm64** (#1929): the same source, flags and `config.h` match all 424 functions and give the original object's
  sections (its numbered mapping symbols); `MOB_ConfigGetEnumByName`'s `blockName == NULL ? "root" : blockName` is
  arm64's `csel ..., eq` (armv7 matches either spelling). The unit still doesn't link, for two reasons in
  `tools/split64.py`'s model: it splits the object's constant pools into more sections than clang made (named 8- and
  16-byte tables and select pairs it doesn't count as pool entries), so its piece goes without them ("objects
  without their constant pools split out") with 22 sections where ours has 24, and the veneers' names differ; and ld
  tail-merged three of its strings into other objects' (`channels` into pngread's `lost/gained channels`, `pause`
  into OSWrapperInt's, `release` into TouchInterface's `crane_release`), whose pieces have no mergeable string
  sections (journal `2026-11-04-1558-arm64-openal-mpg123.md`).

## Verifying a library

For the libraries done so far, this is scripted: `tools/verify-thirdparty.sh` builds the copies committed in
`thirdparty/` with the original flags and diffs them.

1. Get the upstream source for the identified version.
2. Build it with the original toolchain and flags (and as a unity build where the original was one).
3. Diff each function against the original.
4. If everything matches, the library is done. If not, either the version is wrong or there are local changes:
   record them as patches.

Status:

| Library | Version confirmed | Source obtained | Matches |
|---|---|---|---|
| OpenAL Soft 1.15.1 + Apportable backend | ✅ | ✅ | ✅ 424/424 (with `alConfigMob.c`), with the configuration and the game's changes ([OpenAL Soft](#openal-soft)); **linked from source** by `make` |
| libpng 1.6.34 | ✅ | ✅ | ✅ 438/438, unmodified upstream with the [configuration](#libpng-1634-configuration) above; **linked from source** by `make` |
| zlib 1.1.3 | ✅ | ✅ | ✅ 75/75, unmodified upstream; **linked from source** by `make` |
| mpg123 1.13.3 | ✅ (`layer3.c` from 1.25.3) | ✅ | ✅ 272/272, with the configuration and the game's changes below; **linked from source** by `make` |
| libjpeg 6b | ✅ | ✅ | ✅ 189/189, with the configuration and the game's changes above; **linked from source** by `make` |
| NVIDIA helpers (math, DDS, images, shaders, log, threads) | ✅ SDK v10.10 | ✅ (not `nv_thread`: decompiled) | ✅ 84/84 with the changes below, in the OS wrapper's unity build |

### Linked from source

Once a library matches, the build links it from `thirdparty/` instead of the original's pieces (zlib, libjpeg,
libpng, mpg123 and OpenAL Soft since 2026-11-02): `config/thirdparty.csv` maps the units' sources in the original
tree to the vendored files, and
`tools/configure.py` compiles them with `tools/cc.sh --lib` and grafts them like decompiled units
([source-layout.md](source-layout.md#the-build)). A row is either a directory (`source` and `path` ending in `/`;
the unit's file name is looked up under `thirdparty/<path>`, ignoring case: libjpeg's `JCAPISTD.C` is `jcapistd.c`)
or one file (a unity build's wrapper such as `Code/Android/MPG123.c`); `flags` adds compile flags (include
directories, defines). Only `thirdparty`-area units are mapped, so these are never counted in progress
(`tools/report.py` leaves the area out); `make diff` checks their functions with the decompiled ones'. A unit whose
file isn't found stays its piece. `tools/verify-thirdparty.sh` still builds and diffs each library on its own (for
libraries not linked yet), but only `make` checks which functions they call (libjpeg's `jmemnobs.c` matched
funcdiff while still calling `malloc`). libjpeg's row (`Code/jpeg/,jpeg-6b/,`) maps all 46 of its units,
also the 10 with no code, whose debug info comes from their pieces through the graft like everyone else's; the game's
`Code/jpeg/jpeg.cpp` isn't in the `thirdparty` area, so it builds from `src/`. libpng's row
(`RWMBR/SDK/tool/png/lpng1012/,libpng-1.6.34/,-Ithirdparty/zlib-1.1.3 -ffinite-math-only -DPNG_ARM_NEON_OPT=0`)
maps its 15 units; RenderWare's `RWMBR/SDK/tool/png/rtpng.cpp` next to them is counted and builds from `src/`.
mpg123's row is a file row,
`Code/Android/MPG123.c,mpg123-1.13.3/MPG123.c,-Ithirdparty/mpg123-1.13.3/Mobile -ffinite-math-only`: the unity file
is ours, its configuration directory goes on the include path, and the library needs the game's
`-ffinite-math-only`, which `--lib` leaves out. OpenAL Soft's row maps the unity
build's wrapper (`Code/Android/OpenALSoftInt.c,openal-soft-1.15.1/OpenALSoftInt.c,...`) with its include directories,
`-DANDROID` and `-ffinite-math-only`; the wrapper includes the decompiled `alConfigMob.c` from `src/`, the one part
of a mapped unit `tools/report.py` counts (it treats a mapped unit as built from source).
In CI they compile in `make compile`'s sandboxed step with the decompiled units, from `main`'s `thirdparty/` and
`config/thirdparty.csv` (a pull request's copies aren't taken).

To link the next library: vendor it (above), add its row, run `make`; a unit that doesn't match yet makes the
library differ, so map only what matches (file rows) or fix it first.

## Vendored copies

Everything the build needs that isn't the game or in the Nix shells is **committed under `thirdparty/`** (user
decision, 2026-10-31; before, `tools/fetch-thirdparty.sh` downloaded it into `build/thirdparty`). A checkout builds
with nothing but the game's `lib/`; CI fetches only the APK. The layout is the one `build/thirdparty` had:

| Directory | What | Upstream | Our changes |
|---|---|---|---|
| `thirdparty/zlib-1.1.3/` | the 14 sources the original has, their headers, `README` | `zlib-1.1.3.tar.gz` from zlib.net/fossils | none |
| `thirdparty/jpeg-6b/` | the 47 library sources the original has (10 compile to nothing), their headers, `README` | `jpegsrc.v6b.tar.gz` from ijg.org | our `jconfig.h`; `jmorecfg.h`; the game's `jerror.c` and `jmemnobs.c` ([configuration](#libjpeg-6b-configuration)) |
| `thirdparty/libpng-1.6.34/` | the 15 sources the original has, their headers, `pnglibconf.h` (upstream's `scripts/pnglibconf.h.prebuilt`), `LICENSE` | `libpng-1.6.34.tar.gz` from download.sourceforge.net | none ([configuration](#libpng-1634-configuration)) |
| `thirdparty/mpg123-1.13.3/` | the 24 sources the unity build includes (`src/libmpg123/`), the headers they include, `COPYING`, `AUTHORS` | `mpg123-1.13.3.tar.bz2`, `layer3.c` from `mpg123-1.25.3.tar.bz2` (sourceforge) | our `MPG123.c` (the unity file), `Mobile/config.h` and `Mobile/mpg123.h` (`Mobile/mpg123.h.in` is upstream's); 1.25.3's `layer3.c`; line shifts in five files ([configuration](#mpg123-1133-configuration)) |
| `thirdparty/openal-soft-1.15.1/` | the sources and headers the unity build includes (upstream's layout), Apportable's `android.c`, `audiotrack.c` (in `Alc/backends/`) and `apportable_openal_funcs.h`, `README`, `COPYING` | `openal-soft-1.15.1.tar.bz2` from openal-soft.org; apportable/openal-soft at `9658f0d` | our `config.h` and unity build wrapper `OpenALSoftInt.c`; the game's ([OpenAL Soft](#openal-soft)) |
| `thirdparty/nvidia-tegra/` | the 17 samples pack files the OS wrapper's unity build includes | amitahire/Tegra_NDK_HeightMap at `726c780` | the game's ([NVIDIA Tegra helpers](#nvidia-tegra-helpers)) |
| `thirdparty/ndk-r15c-windows/` | `llvm/bin/clang.exe`, `libwinpthread-1.dll`, `llvm/lib64/clang/5.0.300080/include/` (the original's compiler, [toolchain.md](toolchain.md#the-windows-host)) and `libgcc.a` (the relink's, [source-layout.md](source-layout.md#the-relink)), ~67 MB | `android-ndk-r15c-windows-x86_64.zip` (dl.google.com) | none |

- **Provenance:** each directory's `VENDOR.md` gives the upstream URL, the archive's (or each file's) sha256, which
  files were taken and which were left out. The NDK files' sha256s are in `thirdparty/ndk-r15c-windows/llvm.sha256`
  and its `VENDOR.md`.
- **Our changes are applied in place;** `thirdparty/patches/` keeps them as diffs against upstream
  (`jpeg-6b/jmorecfg.h.patch`, `jpeg-6b/jerror.c.patch`, `jpeg-6b/jmemnobs.c.patch`,
  `mpg123-1.13.3/<file>.patch` for five files, `nvidia-tegra/oswrapper.patch`, `openal-soft-1.15.1/*.patch`, one per
  file), the record of what differs. Change a vendored file
  and its patch together.
- **Left out:** whatever the build doesn't use: build scripts and makefiles (none of upstream's build scripts are
  run), example programs, applications, test data and most documentation; the library sources the original doesn't
  have (libjpeg's other memory managers); the rest of the samples
  pack; the rest of the NDK. Each `VENDOR.md` lists them.
- **Licences:** mpg123 is under the GNU LGPL 2.1 (`thirdparty/mpg123-1.13.3/COPYING`) and OpenAL Soft under the GNU
  LGPL (version 2 or later; `thirdparty/openal-soft-1.15.1/COPYING`), which allow redistributing their source,
  changed or not, with its notices; Apportable's backend files are from the same LGPL project. zlib's licence
  (`thirdparty/zlib-1.1.3/README`, `zlib.h`), the IJG licence (`thirdparty/jpeg-6b/README`, "LEGAL ISSUES") and
  libpng's (`thirdparty/libpng-1.6.34/LICENSE`) allow redistribution with their notices, which are kept. The NDK
  binaries are under the NDK's licences: LLVM/Clang's University of Illinois/NCSA licence, the GPL with the GCC
  Runtime Library Exception for `libgcc.a`, MinGW-w64 winpthreads' MIT-style licence for `libwinpthread-1.dll`, and
  the Android SDK terms the NDK zip comes under. **The NVIDIA helpers' licence is unconfirmed:** their headers say
  "Copyright (c) 2007-2012, NVIDIA CORPORATION. All rights reserved." with a warranty disclaimer and no
  redistribution terms, and the copy they're from is a third party's GitHub repository of NVIDIA's samples pack,
  without the pack's licence agreement. Check it (the pack's EULA) before the repository is published.
- **Updating or checking them:** `tools/vendor-thirdparty.sh` (maintenance only; the build never runs it) downloads
  the upstream files into `build/vendor/` (checking every sha256), applies `thirdparty/patches/` (and copies our
  `jconfig.h` and OpenAL Soft's `config.h` and `OpenALSoftInt.c`), takes the files the build uses and diffs the result with `thirdparty/`; the NDK binaries are checked
  against their sha256s, and downloaded again only with `--ndk` (~62 MB of range reads, `tools/zipmember.py`).
  `--update` writes the result over `thirdparty/` instead (keeping the `VENDOR.md` files): to move to another
  version, change the URL, sha256 or file list there, run it with `--update`, update the `VENDOR.md` and check with
  `make` and `tools/verify-thirdparty.sh`. Downloads are untrusted data: the script only unpacks, patches and
  compares them, and keeps them under `build/`.
- **A change to them is a change to the build:** CI builds a pull request with its own `thirdparty/` (since
  2026-11-30, [workflow.md](workflow.md#ci)), so a change there is reviewed as such (`.github/CODEOWNERS`).
