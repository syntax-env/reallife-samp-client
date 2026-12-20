# 2026-10-18: Compile flags recovered

**Done**

- Wrote `tools/funcdiff.py`: compares each function in our objects with the original, ignoring bytes the linker
  fills in (relocations). Caches the original's function table in `build/.cache`.
- Recovered the compile flags by building zlib 1.1.3, libjpeg 6b and two game functions and diffing them. Results
  in [toolchain.md](toolchain.md#compile-flags).
- Recovered libjpeg's configuration (`jconfig.h` / `jmorecfg.h`) with a greedy search over its feature switches.
  Results in [third-party.md](third-party.md#libjpeg-6b-configuration).
- Made the experiments reproducible from the repo: `tools/cc.sh` (original flags), `tools/fetch-thirdparty.sh` and
  `tools/verify-thirdparty.sh` (zlib and libjpeg, with the libjpeg configuration in `thirdparty/jpeg-6b/`), and
  `experiments/flags/General.cpp` (the two matching game functions).
- Wrote `CLAUDE.md` as a handoff for future agents.

**Learned**

- **Flags:** `-O2 -g -mthumb -march=armv7-a -mfpu=neon -mfloat-abi=softfp -fpic -fno-strict-aliasing
  -fstack-protector -funwind-tables -fno-exceptions -fno-rtti`, no `-ffunction-sections`. **Game code additionally
  uses `-ffinite-math-only`** (or `-fno-honor-nans`); the libraries don't.
- **`-g` changes code generation** in this clang: without it some branches become `cbz` where the original has
  `cmp` + `beq`. Debug info is required for matching.
- **zlib 1.1.3 matches completely** (75/75 functions), unmodified.
- **libjpeg 6b matches 185/189** with a customised configuration: 1-byte `boolean`, `INT32` as `int`,
  `MAX_COMPONENTS` 4, `RGB_PIXELSIZE` 4, and most optional features disabled. The rest are source changes (a cut-down
  message table, something in `jchuff.c`).
- **First game code matches:** `CGeneral::LimitAngle` and `CGeneral::LimitRadianAngle` (`Core/General.cpp`),
  written from the logic known from the PC reverse-engineering projects. `LimitRadianAngle` only matched with the
  clamp written as `Min(Max(angle, -25.0f), 25.0f)`, not as `if`/`else`.
- Struct layouts can be checked against DWARF before diffing code: that's how the 1-byte `boolean` was found.

**Decided**

- Use the flags above as the project's baseline, with `-ffinite-math-only` for game code only.

**Next**

- Check the flags on more game code, especially C++-heavy code (classes, virtual calls, templates), and the
  RenderWare and OS wrapper code, which may have been separate projects with different flags.
- Generate headers from DWARF.
