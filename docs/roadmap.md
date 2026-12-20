# Roadmap

Status: ✅ done · 🚧 in progress · ⬜ not started

## Phase 0: Investigation and setup

| | Milestone | Notes |
|---|---|---|
| ✅ | Identify the compiler | Android clang 5.0.300080, NDK r15c, its Windows build (the build runs it under wine). See [toolchain.md](toolchain.md) |
| ✅ | Check for debug info and symbols | Full DWARF v4 and symtab in both `libGTASA.so` builds. See [binaries.md](binaries.md) |
| ✅ | Development environment | devenv with NDK r15c, LLVM, Ghidra, jadx, apktool, Python |
| ✅ | Project and docs structure | `README.md`, `docs/` |
| ✅ | Inventory third-party code | OpenAL Soft, libpng, zlib, mpg123, libjpeg, NVIDIA samples. See [third-party.md](third-party.md) |
| ⬜ | Register the project on decompilati.onl | See [progress-tracking.md](progress-tracking.md) |

## Phase 1: Matching build of `libGTASA.so` (armv7)

| | Milestone | Notes |
|---|---|---|
| ✅ | Recover the exact compile flags | zlib matches 75/75, libjpeg 189/189 (with the game's source changes), libpng 438/438, mpg123 272/272, OpenAL Soft 424/424; game C++ (classes, vtables), RenderWare and OS wrapper samples match 47/49. C++ standard and defines still unknown. See [toolchain.md](toolchain.md#compile-flags) |
| ✅ | Source and verify third-party libraries | Versions confirmed; zlib, libjpeg, libpng, mpg123 (unity build, with 1.25.3's `layer3.c`), OpenAL Soft (1.15.1 + Apportable's backend, unity build; its `alConfigMob.c` decompiled) and the NVIDIA helpers (SDK v10.10, in the OS wrapper unity build) built from upstream. Not counted in progress. See [third-party.md](third-party.md#verifying-a-library) |
| ✅ | Generate headers from DWARF | `tools/dwarf2h.py`: 1,167/1,179 headers compile on their own (all game headers but one), 13,878 layout asserts pass, all 12 templates rebuilt and their 101 instances match. Missing: inline bodies, macros. A reference for hand-written headers, not the source. See [headers.md](headers.md) |
| ✅ | Split the original binary into per-unit objects | `tools/split.py`: 715 pieces (ELF objects with their original input sections, symbols and DWARF slices) relink into a **byte-identical** `libGTASA.so`, the whole file. See [source-layout.md](source-layout.md#the-relink) |
| 🚧 | Per-function diffing | `tools/funcdiff.py` works for single objects; objdiff (or equivalent) still to evaluate for the full project |
| ✅ | Build system | `make`: every unit from its source under `src/` or from its piece, linked as the original was and compared; byte-identical with all pieces. See [source-layout.md](source-layout.md#the-build) |
| ✅ | Decompiled units in the matching build | `tools/graft.py` gives a compiled object its piece's debug info; pieces carry their COMDAT groups, so a unit's inline copies are discarded as in the original. See [source-layout.md](source-layout.md#the-build) |
| ✅ | Progress reporting | `tools/report.py` and CI; live on [decompilati.onl](https://decompilati.onl/projects/grand-theft-auto-san-andreas-android-v2-10), badges in the [README](../README.md) ([progress-tracking.md](progress-tracking.md)) |
| ✅ | Decompile game code | 200 GitHub issues: 6 header chunks (#1–#6) and 194 unit chunks (#7–#200) of up to ~20 KB of code, all closed; `wip/` and `config/nonmatching.csv` are empty (2026-11-05). Progress: `make report` and the decompilati.onl badges in the [README](../README.md). See [workflow.md](workflow.md) |
| ✅ | Fully matching `libGTASA.so` | Byte-identical, the whole file, with every unit that has code built from `src/` (third-party code from `thirdparty/`). Shapes that match without evidence are marked `// FAKEMATCH` and tracked as `cleanup` issues |
| ✅ | Build without the game files | `make` and `make ARCH=arm64` need no APK and no `lib/` (2026-11-30): the original's DWARF and symbols, without code or data, zstd'd under `orig/`, stub libraries from text, a SHA-256 check; CI has no secrets and runs on forks' pull requests. See [source-layout.md](source-layout.md#the-build), [workflow.md](workflow.md#ci) |
| 🚧 | FAKEMATCH cleanup | One `cleanup` issue per workaround: find the source the line table and DWARF back, using both binaries (arm64 as a second oracle) and the compiler traces ([decompiling.md](decompiling.md) §5) |
| 🚧 | Intent and naming | A `Name constants` and a `Clean up for intent` issue per chunk: names from the DWARF (each unit's enums and named constants against the original's compile unit), then the source made to say what it means, bytes and DWARF unchanged. See [workflow.md](workflow.md) |

Why armv7 first: it's 32-bit like the PC executable, so struct layouts, pointer sizes and padding carry over to phase 2.
arm64 is matched alongside from the same source:

| | Milestone | Notes |
|---|---|---|
| ✅ | arm64 compile and report | Every unit compiles for arm64 (`make compile ARCH=arm64`); its own report version. See [toolchain.md](toolchain.md#arm64-flags), [progress-tracking.md](progress-tracking.md#arm64) |
| ✅ | Split and relink the arm64 binary | `tools/split64.py`: 715 pieces relink into a **byte-identical** arm64 `libGTASA.so`. See [source-layout.md](source-layout.md#the-arm64-relink) |
| ✅ | arm64 build from source | `make ARCH=arm64`: the units that link from source and the pieces, byte-identical (`config/nonmatching-arm64.csv` lists the others). See [source-layout.md](source-layout.md#the-arm64-build) |
| ✅ | Every unit from source on arm64 | `config/nonmatching-arm64.csv` is empty (2026-11-05): `make ARCH=arm64` links every unit with code from `src/`, byte-identical. The per-architecture code is the original's conditionals (`Pools.h`, `arch64define.h`, `Arch64Serialize.h`) and `#pragma pack(push, 4)` where the arm64 DWARF proves it |
| ✅ | arm64 pull request checks | CI's `arm64` job builds the pull request for arm64 and checks `make ARCH=arm64` stays identical (was `verify / match arm64` until 2026-11-30) |

## Phase 2: PC build

| | Milestone | Notes |
|---|---|---|
| ⬜ | Compare the matched source against the PC executable | Identify shared code and PC-specific behaviour |
| ⬜ | Plan the platform layer | Renderer (RWMBR on desktop GL vs RW 3.6 D3D9), input, audio, OS wrapper |
| 🚧 | Native Linux build | i386, SDL2 and the game's GLES2 renderer, in `port/linux` (its [README](../port/linux/README.md)); movies and online services are stubs, 64-bit doesn't compile yet |
| ⬜ | Working PC build | |

See the [PC port notes](../README.md#notes-on-the-pc-port) in the main README.
The 1.0 executable's compiler (Visual Studio .NET 2002 RTM: `cl` 13.00.9466, `link` 7.00.9466) is in
[toolchain.md](toolchain.md#the-pc-versions-compiler-phase-2).
