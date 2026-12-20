# 2026-11-02: OpenAL Soft linked from source, alConfigMob.c decompiled (#1369, #1370)

## Done

- **OpenAL Soft 1.15.1 is vendored** in `thirdparty/openal-soft-1.15.1/` (the release tarball, sha256
  `0e29a162...b056`, upstream's layout) with Apportable's `android.c`, `audiotrack.c` and `apportable_openal_funcs.h`
  from apportable/openal-soft at `9658f0d` (each file's sha256 in `tools/vendor-thirdparty.sh` and `VENDOR.md`).
  The game's changes are one patch per file in `thirdparty/patches/openal-soft-1.15.1/`; `config.h` and the unity
  build's wrapper `OpenALSoftInt.c` are ours. `tools/vendor-thirdparty.sh` re-creates the directory (`fetch_tar` now
  unpacks any compression, for the `.tar.bz2`).
- **All 424 functions of `Code/Android/OpenALSoftInt.c` match** and `make` links the unit from source
  (`config/thirdparty.csv`: a file row with the include directories, `-DANDROID` and `-ffinite-math-only`); `make`
  and `make clean && make` are identical. `tools/verify-thirdparty.sh` checks it too (424/424).
- **`alConfigMob.c` is decompiled** (`src/OSWrapper/OAL/Soft/alConfigMob.c`, `Include/alConfigMob.h`), 13/13
  functions, 708 bytes, first try; the wrapper includes it from `src/` as the original did
  (`#include "OAL/Soft/alConfigMob.c"`, `-Isrc/OSWrapper`). `tools/report.py` now treats a unit mapped in
  `config/thirdparty.csv` as built from source, so `make report` counts it: Platform `OpenAL/alConfigMob.c` 708/708
  bytes matching and linked (the other mapped units are in the `thirdparty` area, which isn't counted).
- Docs: `docs/third-party.md` (a new "OpenAL Soft" section, status, linked from source, vendored copies, licences),
  `docs/toolchain.md` (both maths flags confirmed for OpenAL Soft), `docs/progress-tracking.md`,
  `docs/source-layout.md`, `docs/roadmap.md`, `CLAUDE.md`.

## Learned

- **The wrapper's include order is in `.text`:** clang creates a function where it's first defined or referenced,
  so a file's first function that nothing referenced before places the file. The order came out nearly
  alphabetical (`alAuxEffectSlot`, `alBuffer`, `ALc`, `alcConfig`, ... `ALu`, `android`, `bs2b`, `null`, `panning`)
  with later additions after (`audiotrack`, `alcDedicated`, `mixer_c`, `mixer_inc`, `helpers`, `alConfigMob`,
  `hrtf`, `loopback`, `opensl`). The wrapper includes `mixer_inc.c` itself after `mixer_c.c`, with no `SUFFIX`:
  that's where `MixDirect_Hrtf_SUFFIX` comes from (the file table names `mixer_inc.c` twice, from two directories).
- **`__FILE__` in assert messages** (`C:/Projects/OSWrapper\OAL/Soft/helpers.c`): clang.exe joins the include
  directory and the included name with a backslash. Redefining `__FILE__` in the wrapper before each include gives
  the same strings without touching the sources; `__LINE__` then tells line shifts (`alAuxEffectSlot.c`'s assert is
  one line earlier than upstream's).
- **Flags:** the game's `-ffinite-math-only` (301 vs 268 functions before the game's changes) and
  `-fno-math-errno` (424 vs 321 with `-fmath-errno`): OpenAL Soft was compiled like the game, not like libjpeg. That
  settles one of the open flag questions for OpenAL Soft.
- **Configuration from the code:** no `lrintf` (`EchoDeviceUpdate` converts directly), no `dlfcn.h` (the symbol set
  has no `LoadLib`/`GetSymbol`), `fesetround`, `pthread_setschedparam`, no SIMD mixers, hand-aligned `al_malloc`.
- **The game's changes were found by function:** symbol set first (`AudioSetHRTF`, `PauseOpenSLES`,
  `alcGetDeviceReferenceCount`, `alcDeviceEnableHrtfMOB`, `alEffect_null_*`, `LoadData_Mix`), then the functions
  whose size differed, then same-size ones (layout knock-ons: once the sizes matched, they all matched but three).
  `tools/locals.py`'s inlined calls showed which configuration reads go through `alConfigMob.c` (all but
  `excludefx` and `format`), and a new local `useHRTF` in `ALu.c` showed the mixers follow `ex.HrtfEnabled`.
- **`make`'s compare caught what funcdiff can't:** with 424/424, the library still differed: the AudioTrack
  backend's function table has the default lock functions (relocated words, zero in the file, so `--ptrs` shows 0).
  Counting `.rel.dyn` relocations per symbol, ours against the original's, found it.
- **Commons:** `RTPrioLevel` and `DisabledEffects` are tentative definitions in our object as in the original; the
  relink resolves them to `libOpenAL32.so` like the original link (`split.py`'s `PATCHED_LIBS`/`LATE_COMMONS`), so
  nothing special is needed.
- The patches place the game's code where it belongs but don't reproduce War Drum's line numbers (the DWARF's show
  where they were: `ALc.c` is up to 70 lines longer). The graft takes the debug info from the piece, so they don't
  affect the build; matching the line table would be a nicety.

## Next

- Switch the game's audio units from the hand-written `src/OSWrapper/OAL/Soft/AL/al.h`/`alc.h` to the real headers
  in `thirdparty/openal-soft-1.15.1/include/AL/`: a follow-up once this is on `main` (CI compiles a pull request's
  `src/` against `main`'s `thirdparty/`).
- Optionally make the patches line-exact (`tools/lines.py` on each changed function, as for libjpeg).
- libpng (#1367) and mpg123 (#1368) are the other libraries.
