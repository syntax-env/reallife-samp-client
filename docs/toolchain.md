# Toolchain

## Original compiler

| | |
|---|---|
| Compiler | `Android clang version 5.0.300080 (based on LLVM 5.0.300080)` |
| NDK | **r15c** (`15.2.4203891`), confirmed |
| Linker / assembler | GCC 4.9 binutils from the same NDK (`GCC: (GNU) 4.9.x 20150123 (prerelease)` in `.comment`) |
| C++ runtime | system `libstdc++` (not libc++) |
| IDE | Visual Studio with NVIDIA Nsight Tegra (`AndNSight` in the compile directory) |

How the NDK was confirmed:

- The DWARF include paths point at `C:/NVPACK/android-ndk-r15c/...` (thousands of references, in both the armv7 and arm64 builds), so it was the NDK that shipped with NVIDIA's NVPACK, on Windows.
- NDK r15c's `toolchains/llvm/prebuilt/linux-x86_64/AndroidVersion.txt` reports `5.0.300080`.
- `ndk-clang --version` prints the same string as the binaries' `.comment` section.
- An object compiled with it has an identical `.comment` string.

The version string alone doesn't identify the NDK: r16b's clang reports the same `5.0.300080` (it's the LLVM revision
both are based on). An earlier version of these docs wrongly named r16b for that reason.

### The compiler's source

NDK r15c's `toolchains/llvm/prebuilt/{linux,windows}-x86_64/repo.prop` both pin the sources the compiler was built
from (checked 2026-10-31, the Windows one read from the Windows NDK zip):

| Repository | Commit |
|---|---|
| `https://android.googlesource.com/platform/external/llvm` | `40629e6d4dbbaa22cf42174790b45a8075ed3971` |
| `https://android.googlesource.com/platform/external/clang` | `d3aef9bb1abef05fe425b86e8023214d39fe6acd` |

These are Android's forks: upstream **r300080** (merged as the topic `r300080` on 2017-04-27, five months before the
LLVM 5.0 release) plus a few later merges on Android's `dev` branch. In LLVM: GVN Hoist disabled (it's off,
`enable-gvn-hoist` defaults to false), the PR33031 fix to the stack-offset estimate for spills, an ArgPromotion fix;
the rest are build changes. **Explain a mechanism from these trees, not from the 5.0 release**: pass order,
thresholds and patterns may differ. To read them without touching a clone's checkout:
`git -C llvm archive 40629e6d4dbb | tar -x -C build/clang-r15c-src/llvm` (and the same for clang); `git log
--first-parent` from the `r300080` topic merge lists Android's changes.

### A debug build of the compiler

The NDK's clang is a release build, so LLVM's `-debug-only=<pass>` traces (register allocation, instruction
selection, jump threading, machine sinking, branch folding...) are compiled out of it. `tools/build-debug-clang.sh`
downloads the pinned sources above as gitiles tarballs (~50 MB; or exports them from clones given as arguments),
checks each extracted tree against the commit's git tree hash (the tarballs aren't byte-stable, so no sha256), and
builds them with assertions on (Release, ARM and AArch64, GCC with libstdc++ like `clang.exe`'s mingw build; ~5 minutes at
`-j16`) into `build/clang-r15c-build`. This runs LLVM's own CMake scripts: the one exception to the rule against
running downloaded build scripts (CLAUDE.md's Gotchas; user decision, 2026-10-31). `tools/cc-debug.sh` compiles with
it using `tools/cc.sh`'s flags, plus any `-mllvm` options:

    tools/cc-debug.sh src/Code/Core/World.cpp /tmp/w.o -Isrc -mllvm -debug-only=regalloc 2> trace.txt

`--arch arm64` (or `GTASA_ARCH=arm64`) compiles for arm64, with `tools/cc.sh`'s arm64 flags. Measured (2026-11-05, every
unit of both builds): 711/711 objects equal `clang.exe`'s without their debug info, on each architecture.

The same build has LLVM's `opt` and `llc` (`build/clang-r15c-build/bin`): `tools/cc.sh --arch arm64 --ir` compiles IR
with them, as `clang -x ir` drops `-ffp-contract=fast` ([decompiling.md §5](decompiling.md#5-working-from-the-ir)).
A build made before they were added gets them (and the AArch64 target) by running `tools/build-debug-clang.sh` again.

**Measured** (2026-10-31, 668 objects: every unit in `build/units.mk`, 48 newer `src/`/`wip/` sources, zlib with
`--lib`): with `msqsort.so` preloaded (an MSVC-CRT-style `qsort`, `experiments/host-qsort/`, the wrapper's
default) its code (allocated sections and relocations) and `.debug_loc` equal `clang.exe`'s on **668/668**. Without
the preload it equals `ndk-clang`'s code on 667/668: the exception is `TaskCarAccessories.cpp`, where it gives
`clang.exe`'s code, which supports the guess that libstdc++'s vs libc++'s unstable `std::sort` is the other host
effect (#the-windows-host; which sort is still **unconfirmed**). A trace doesn't change the object, and assertions
changed no code. Build notes: the only source edit is `CMP0051` set to `NEW` (CMake 4 refuses `OLD`); Android's own
`clang/Config/config.h` configures the driver as Android's build did (hence the `lib64` symlink).

### The Windows host

The original was built with the Windows-hosted NDK (`prebuilt/windows-x86_64`), and so is ours: `tools/cc.sh` runs
its `clang.exe` under wine (below). The Linux-hosted one from the same release (`ndk-clang`) has the same LLVM
revision, but not the same build: the Linux `clang` is linked against libc++ and glibc, the
Windows `clang.exe` was built by mingw-w64 GCC 4.8.3 (libstdc++ inside the executable) and imports `msvcrt.dll`'s
`qsort`. **Measured** (2026-10-31, `experiments/wine-clang/`: `clang.exe` under wine with `tools/cc.sh`'s flags, on
all 627 units with a source): 625 units build identical with both (every allocated section and relocation),
including every `src/` unit, so none of `config/nonmatching.csv`'s functions is a host difference. Two `wip/` drafts
differ, both through **use-list order** (which unstable sort a pass's equal elements go through):

- `Automobile.cpp`: `clang.exe` matches all 133 functions (`ndk-clang` 130: `UpdateWheelMatrix` and two whose
  offsets follow from its size). An MSVC-CRT-style `qsort` preloaded into `ndk-clang` (`LD_PRELOAD`,
  `experiments/host-qsort/msqsort.c`) does the same: LLVM's `array_pod_sort` is the host's `qsort`, stable on glibc,
  not on Windows (instcombine's PHI slicing; [symptom](symptoms/host-qsort-order-changes-phi-uses.md)).
- `TaskCarAccessories.cpp`: `CTaskComplexGoToCarDoorAndStandStill::CreateFirstSubTask` is 444 bytes from
  `ndk-clang` and 660 from `clang.exe`, the original's size and code but for two swapped literal-pool entries. The
  `qsort` preload doesn't change it. The two compilers' IR first differs after SROA on the function: `pPed`'s 29
  uses come out in another order, and InstCombine's `isKnownNonNullFromDominatingCondition` (which looks at a
  value's first 20 users) then puts `nonnull` on different calls, which changes what SimplifyCFG sinks. Probably
  (**unconfirmed**) SROA's `std::sort` of its alloca slices, which compare equal for every load of the same slot:
  libc++'s and libstdc++'s unstable sorts leave equal elements in different orders. That sort is inlined into each
  `clang` binary, so no preload can emulate it.

**So the build compiles with `clang.exe` under wine** (user decision, 2026-10-31; before, it used `ndk-clang` and
these measurements were made with `experiments/wine-clang/`). The `qsort` preload was the other candidate; it was
dropped because it covers only `qsort` (not `std::sort`, inlined into each binary) and is a reimplementation from
memory of the CRT's sort, where `clang.exe` is the original's own program. How it runs:

- `clang.exe`, the `libwinpthread-1.dll` next to it and its builtin headers (`lib64/clang/5.0.300080/include`, the
  same files as the Linux NDK's) are **committed** in `thirdparty/ndk-r15c-windows/llvm/` (user decision,
  2026-10-31; ~62 MB), in the NDK's layout, so `clang.exe` finds its `-resource-dir` itself. They were taken from
  the official `android-ndk-r15c-windows-x86_64.zip` with HTTP range reads (`tools/zipmember.py --tree`; ~60 MB of
  the 850 MB archive), each file checked against `thirdparty/ndk-r15c-windows/llvm.sha256`; provenance in
  `thirdparty/ndk-r15c-windows/VENDOR.md` and [third-party.md](third-party.md#vendored-copies).
  Nothing else of the Windows NDK is used: the sysroot and libc++ headers are the Linux NDK's
  (`$ANDROID_NDK_HOME`), read through wine's `Z:` drive. `clang.exe` compiles C++ too (`-x c++`; `clang++.exe` is
  the same program under another name).
- `wine` (`wine64Packages.minimal`, wine 11.0, pinned by the Nix shells: `devenv.nix`, `nix/ci-shell.nix`) runs it.
  `tools/cc.sh` keeps the build's own prefix in `build/wine` (made by the first compile: `wineboot`, without Mono,
  Gecko or a window, serialised with `flock`), with `WINEDEBUG=-all`. The `-MF` dependency file and the object go
  to a short temporary directory first: `clang.exe` can't write a path longer than Windows' 260-character
  `MAX_PATH` (`unable to open output file ...: 'Invalid argument'`). Long *input* paths fail too, more quietly:
  a source under a deep directory (an agent's scratch directory under `/tmp/claude-.../scratchpad/...`) stops
  resolving its `#include`s. Compile experimental copies of `src/` from a short path, e.g. a copy of the tree under
  the worktree's `build/` (seen 2026-11-02, `docs/journal/2026-11-02-1320-fakematch-cleanup-r6.md`).
- Deterministic: three runs gave identical objects, and objects compiled inside the (since removed) `tools/verify-pr.sh`'s
  bubblewrap sandbox (another prefix, another `/tmp`) are byte-identical to ones compiled outside. Wine's `msvcrt.dll` is
  Wine's own implementation, not Microsoft's; that its `qsort` orders equal elements as the original's host did is
  shown only by `UpdateWheelMatrix` matching (**unconfirmed** in general; a wine update could in principle change
  it, which is why the shells pin wine).
- Cost (32 threads): a full `make compile` (628 objects) takes 33 s instead of 7 s; one unit 1.5 s instead of 0.9 s
  for `Automobile.cpp`, 0.2–0.4 s instead of 0.04 s for a small one (wine's start-up). Wine only runs where Unix
  sockets are allowed (`wineserver`): Claude Code's Bash sandbox blocks them with seccomp (`wineserver: socket:
  Operation not permitted`, or "Bad system call"), so builds run outside it; bubblewrap without a seccomp filter is fine.
- `GTASA_CLANG=linux tools/cc.sh ...` (or `GTASA_CLANG=linux make`, after touching what should rebuild) uses the
  Linux `ndk-clang`/`ndk-clang++` instead: faster and without wine, for experiments and to tell a host difference
  from a source one. `Automobile.cpp` gets 130 of its 133 functions with it and `TaskCarAccessories.cpp` 372 of its
  373, so with those units in `src/` the library isn't identical.

A function stuck on a use-list order (a `nonnull` on some calls but not others, uses rewritten in another order,
tails merged differently) is now compiled by the original's compiler, so look in the source first. The switch
case-order FAKEMATCHes are not host differences: eight of them, put back in line order, built the same with and
without the preload (`ProcessCommands300To399`, `StoreShadowToBeRendered`, `ProcessMenuOptions`,
`ProcessFileActions`, `IsItTimeForNewcam`, `RpGeometry2dEffectStreamRead`, `CPhoneInfo::Update`, `ProcessEvents`).
Their cause is in the source: empty case labels that SimplifyCFG removes
([symptoms](symptoms/case-out-of-line-order-needs-an-empty-label.md)).

Nor are the FAKEMATCHed declaration orders: none of the seven tested (#532, #706, #802, #804, #809,
#812, #814) matched with the DWARF's order and the preload. Those come from mem2reg's processing order, which is
deterministic ([symptoms/mem2reg-phi-order.md](symptoms/mem2reg-phi-order.md)).

Store order is deterministic too (LLVM 5's source, checked with test functions on 2026-10-31): the DAG combiner
re-chains a run of stores to one base past each other (`findBetterNeighborChains`), the first store of the run keeps
its chain, and the bottom-up scheduler then emits a run of equal-priority stores with its first two swapped (and
again every 19 stores, where `GatherAllAliases` gives up after 18 nodes); MemCpyOpt makes a `memset` of 4 or more
same-byte stores, placed after the last one it scanned and with the second one's line
([symptoms/store-order-from-unchained-stores.md](symptoms/store-order-from-unchained-stores.md),
`tools/storeruns.py`). It's the "two stores to different members often come out in the reverse order" rule.

## The PC version's compiler (phase 2)

The PC version 1.0 executable was built with **Visual Studio .NET 2002 RTM**, with no service pack
installed:

| Tool | Version |
|---|---|
| Compiler | `cl` 13.00.9466 |
| Linker | `link` 7.00.9466 |

Source: the user (2026-10-21). **Unconfirmed** here (the executable isn't in the workspace): its PE Rich header lists
the tool builds that produced it (build 9466 for each) and would confirm it. That's the toolchain a byte-matching PC build would
need; flags aren't recovered yet. Phase 2 is in [roadmap.md](roadmap.md#phase-2-pc-build).

## Development environment

Managed with [devenv](https://devenv.sh) (`devenv.nix`, `devenv.yaml`), loaded by direnv through `.envrc`. If
`devenv` isn't installed, `.envrc` builds it from nixpkgs.

| Tool | Purpose |
|---|---|
| `ndk-clang`, `ndk-clang++` | The Linux build of the original compiler, NDK r15c (`GTASA_CLANG=linux`). Prefixed so it doesn't shadow the host LLVM |
| `wine` (11.0), `flock` | Run the Windows NDK's `clang.exe`, the compiler `tools/cc.sh` uses ([the Windows host](#the-windows-host)) |
| `arm-linux-androideabi-*`, `aarch64-linux-android-*` | NDK GCC 4.9 binutils, on `PATH` |
| `$ANDROID_NDK_HOME`, `$ANDROID_NDK_ROOT` | NDK root |
| LLVM 21 (`llvm-dwarfdump`, `llvm-objdump`, `llvm-readelf`, ...) | Inspecting ARM/AArch64 ELF and DWARF |
| GNU binutils | `readelf`, `nm`, `objdump`, ... |
| Ghidra, jadx, apktool | Disassembly, decompilation, APK/DEX inspection |
| Python with `pyelftools`, `capstone` | Scripting DWARF parsing and disassembly |

`LC_ALL=C` is set in the shell so tool output isn't localised.

The NDK is packaged in `nix/android-ndk-r15c.nix`: the official zip, with prebuilt binaries patched by
`autoPatchelfHook` (they need `libncurses.so.5` / `libtinfo.so.5`).

## Compile flags

Recovered by compiling known source and diffing it against the original with `tools/funcdiff.py` (see
[Checking a match](#checking-a-match)). clang 5 doesn't record command-line flags in DWARF.

### Confirmed

These flags reproduce **zlib 1.1.3 exactly (75/75 functions)**, libjpeg 6b to 186/189 (the other 3 needed the game's
source changes and an empty `INLINE`, see [third-party.md](third-party.md#libjpeg-6b-configuration)), and 47 of 49 game, RenderWare and OS wrapper sample functions in
`experiments/flags/` (the two misses are load scheduling in an inlined 64-byte copy, a source-shape issue).

| Flag | Applies to | Evidence |
|---|---|---|
| `-target armv7-none-linux-androideabi -mthumb` | all | 35,706 Thumb functions; the only 37 ARM-mode functions are CRT stubs and libgcc |
| `-march=armv7-a -mfpu=neon -mfloat-abi=softfp` | all | `.ARM.attributes` (Cortex-A8, VFPv3, NEON). `-mcpu=cortex-a8` gives identical code. `vfpv3-d16` loses 5 zlib functions; `cortex-a9`/`a15` scheduling matches almost nothing |
| `-O2` | all | libjpeg: 129 functions match at `-O2`, 107 at `-O3`, 75 at `-Os` (same other flags) |
| `-g` | all | Changes code generation in this clang: without it, zlib's `fill_window`, `huft_build`, `inflate_blocks`, `deflate_fast`, `deflate_slow` use `cbz` where the original has `cmp` + `beq` |
| `-fno-strict-aliasing` | all | libjpeg's `ERREXIT` macro: the original reloads `cinfo->err` after storing an `int` through it (64 → 129 libjpeg functions) |
| `-fstack-protector` (not `-strong` / `-all`) | all | zlib's `gz_open`, `gzdopen`, `gzprintf` (char buffers) have checks; `-strong` adds checks to functions the original doesn't protect |
| `-fpic` | all | Shared library, GOT-indirect accesses |
| `-fno-exceptions -fno-rtti` | C++ | No personality routine (`__gxx_personality_v0`) or `__cxa_*` imports; no typeinfo symbols at all |
| `-funwind-tables` | all | `.ARM.exidx` / `.ARM.extab` and `__aeabi_unwind_cpp_pr0/1` imports despite no exceptions |
| No `-ffunction-sections` | all | With it, zlib drops to 68/75: same-section tail calls (`gzopen`, `gztell`, ...) get longer branches |
| `-ffinite-math-only` (or `-fno-honor-nans`) | **game code, RenderWare, libpng, mpg123 and OpenAL Soft**, not zlib or libjpeg | `CGeneral::LimitAngle` uses NaN-unaware `bge`/`blt`; `LimitRadianAngle` clamps with NEON `vmax`/`vmin`. RenderWare's `RwBBoxAddPoint` and `RwBBoxContainsPoint` match only with it. Full `-ffast-math` and `-funsafe-math-optimizations` don't match (`CMatrix::SetRotateZ`, `CVector::Normalise`, `LimitAngle`). libjpeg's float DCT matches only *without* it (7/7 vs 2/7), so the libraries were built differently, except libpng (under `RWMBR/SDK`): 16 of its floating-point functions (`png_fixed`, `png_muldiv`, ...) match only with it ([third-party.md](third-party.md#libpng-1634-configuration)). The OS wrapper (`OSWrapperInt.cpp`) uses it too: `AND_FileUpdate`'s select between two doubles is `vcmpe.f64` then `it le` in the original, which needs it; without it clang emits `it ls` (journal 2026-10-30). mpg123 (built in `OSWrapper/`) too: 254/272 of its functions match without it, 272/272 with it (`make_decode_tables`' `lastscale < 0` is `it lt`, not `it mi`). OpenAL Soft too (its unity build): 268 of 420 functions match without it, 301 with it (before the game's changes), all 424 in the end ([third-party.md](third-party.md#openal-soft)) |
| `-D__ANDROID_API__=24` (headers) | game code, libjpeg and libpng | The original imports `rand`, `srand`, `atof`, `strtof` and `sigemptyset`, which the NDK's headers declare as functions only from API 21 on (below that they're inline wrappers: `rand` calls `lrand48`); `CRange2D::GetRandomPointInRange` calls `rand`. libjpeg's `output_message` matches only from API 23 on (`stderr` is a symbol there, `__sF[2]` before), and so does libpng's `png_warning`. It was linked against android-24 too. **Open:** the original also imports `__sF`, so something was compiled with older headers (a library?) |
| `-fno-math-errno` | game code, mpg123 and OpenAL Soft | `CVector::Normalise` uses a bare `vsqrt.f32` with no `sqrtf` fallback call; with math-errno, clang adds a NaN check and a call. `CMatrix::SetRotateZOnly`/`SetRotateZ` only schedule stores between the `sinf` and `cosf` calls without errno. zlib and libjpeg don't call libm, and libpng's calls (`floor`, `frexp`, `modf`, `pow`) give the same code either way, so they can't tell. mpg123 matches 272/272 with it, 268/272 with `-fmath-errno` (`init_layer3`'s `sqrt` is a bare `vsqrt.f64`); OpenAL Soft 424/424 with it, 321/424 with `-fmath-errno` |

`-ffinite-math-only` and `-fno-honor-nans` produce the same code for everything tested so far. Telling them apart
needs a function that depends on infinities.

### Language

| | |
|---|---|
| Game code | C++ (`.cpp`) |
| libjpeg | C++: the `.C` files (uppercase extension) were compiled as C++, so their symbols are mangled |
| zlib, libpng, OpenAL Soft, mpg123 | C |
| C++ standard | **C++14** (`tools/cc.sh` uses `-std=gnu++14`; `gnu++` vs `c++` is **unconfirmed**). C++11 or later in every C++ compile unit including libjpeg: libc++ defines `std::nullptr_t` as `decltype(nullptr)` (the DWARF has it in all 684 C++ units); in C++03 mode it would be a struct. Implicit move-assignment operators (`_ZN8ItemDataaSEOS_`) confirm it. C++14 rather than 11: `new T[n]` with a signed `n` gets clang's negative-count check (`cmp.w r0, #-1; movle.w r0, #-1` before `_Znaj`) up to C++11 and not in C++14, and the original has no such check: NVIDIA's unmodified `nv_hhdds.cpp` (four of them, 2026-10-30) and the drafts that needed an unsigned cast before (`CBug::BeginField`, `BreakableStreamRead`, `war_game_service.cpp`). Switching to `gnu++14` kept `make` identical and lost no `wip/` draft a matching function. Note this NDK's clang defaults to `gnu++98`, so the flag is needed |
| C standard | The 46 C units say `DW_LANG_C99` (clang reports that for C99 and later); the one `C89` unit is the prebuilt libgcc |
| C++ library | **libc++** (`sources/cxx-stl/llvm-libc++`), not gnustl. `tools/cc.sh` adds its include paths (with `sources/android/support/include` and `llvm-libc++abi/include`, as ndk-build does for `c++_static`) to every C++ compile: its `<math.h>` has the `float` overloads the game calls (`acos(float)` inlines to `acosf` in `skeleton.cpp`, the DWARF's `_Z4acosf`). Adding them changed no unit that matched before, and libjpeg stays at 186/189 |

### Still unknown

- `gnu++14` vs `c++14`, and preprocessor defines (the game's own configuration macros; `NDEBUG` is confirmed for
  the OS wrapper's unity build only, whose NVIDIA helpers have no `assert` calls left: `tools/configure.py`).
- Whether any files have per-file overrides. None found so far. `Code/win/event.cpp`'s `PadHandler` looked like a
  candidate (it matched only at `-O3`) until its loops, written zero-based (`for (ButtonNum = 0; ButtonNum < 16; ...)`
  with `ButtonNum + 1` as the button), matched at `-O2`. That shape costs less in clang 5's full-unroll estimate, which
  must stay under 150 at `-O2` (300 at `-O3`). Units that don't match yet get worse at `-O3` (`openglpipe.cpp` 19/20 →
  13/20, `InteriorShop.cpp` 9/10 → 7/10).

### Command line

```sh
ndk-clang++ -target armv7-none-linux-androideabi \
  -gcc-toolchain $ANDROID_NDK_HOME/toolchains/arm-linux-androideabi-4.9/prebuilt/linux-x86_64 \
  --sysroot=$ANDROID_NDK_HOME/sysroot -isystem $ANDROID_NDK_HOME/sysroot/usr/include/arm-linux-androideabi \
  -D__ANDROID_API__=24 \
  -march=armv7-a -mthumb -mfpu=neon -mfloat-abi=softfp \
  -O2 -g -fpic -fno-strict-aliasing -fstack-protector -funwind-tables -fno-math-errno \
  -std=gnu++14 -fno-exceptions -fno-rtti \
  -ffinite-math-only \
  -c file.cpp -o file.o
```

Drop `-ffinite-math-only` for third-party libraries, and use `ndk-clang` for C files.

`tools/cc.sh` wraps all of this: `tools/cc.sh [--lib] [--c|--c++] <source> <output.o>`. It runs the same command line
with the Windows NDK's `clang.exe` under wine instead of `ndk-clang++` ([the Windows host](#the-windows-host)), or with
`ndk-clang`/`ndk-clang++` when `GTASA_CLANG=linux`.

### arm64 flags

The arm64 build (`lib/arm64-v8a/libGTASA.so`) was compiled by the same compiler (same `.comment` and
`DW_AT_producer`, the same `C:/NVPACK/android-ndk-r15c` paths) from the same source tree (the coordinator's
declaration comparison, 2026-11-03: 89,197 of 89,274 declarations present in both DWARFs sit on the same line; the
rest are per-architecture conditionals, below). `tools/cc.sh --arch arm64` (or `GTASA_ARCH=arm64`) compiles for it:

```sh
clang.exe -target aarch64-none-linux-android \
  -gcc-toolchain $ANDROID_NDK_HOME/toolchains/aarch64-linux-android-4.9/prebuilt/linux-x86_64 \
  --sysroot=$ANDROID_NDK_HOME/sysroot -isystem $ANDROID_NDK_HOME/sysroot/usr/include/aarch64-linux-android \
  -D__ANDROID_API__=24 \
  -O2 -g -fpic -fno-strict-aliasing -fstack-protector -funwind-tables -fno-math-errno -ffp-contract=fast \
  [C++: -std=gnu++14 -fno-exceptions -fno-rtti + libc++'s include paths] [game code: -ffinite-math-only]
```

armv7's flags, for the other target (no `-march`/`-mcpu`), plus `-ffp-contract=fast`. **Measured** (2026-11-03) by
compiling every unit with a source (711: `src/` and `thirdparty/`, the tree as of #1677) once per variant and
counting the functions that match `lib/arm64-v8a` byte for byte (`tools/funcdiff.py --counts`):

| Variant (added to the flags above) | Matching functions of 20,575 | |
|---|---|---|
| none (the flags above) | **18,505** | before the pool typedefs (below) and the local-branch masking |
| `-ffp-contract=on` | 17,133 | on the current tree 17,279 against 18,671 (and 17,991 against 19,113 with the masking below); no object gains |
| `-ffp-contract=off` | 16,652 | so `fast`: the original fuses `fmul`+`fadd` into `fmadd`/`fmsub`, also across statements |
| `-fno-finite-math-only` | 16,951 | game code uses it as on armv7 |
| `-fmath-errno` | 17,688 | |
| `-fstrict-aliasing` | 16,901 | |
| `-fstack-protector-strong` / `-fno-stack-protector` | 15,879 / 17,777 | plain `-fstack-protector`, as armv7 |
| `-O3` / `-Os` | 16,435 / 13,240 | |
| `-g0` | 18,205 | `-g` changes code here too |
| `-mcpu=cortex-a53` / `-mcpu=cortex-a57` | 7,297 / 8,180 | generic scheduling |
| `-ffast-math` | 16,140 | |
| `-D__ANDROID_API__=21` / `23` | 18,413 / same as 24 | headers of API 23 or later (`stderr` is a symbol, as on armv7); 23 and 24 give the same code, 24 kept from armv7 (**unconfirmed**) |
| `-fno-unwind-tables` | same | no code change; the original's `.eh_frame` covers game code, so kept (**unconfirmed** whether clang adds it by default for aarch64) |

No variant makes any object match more functions than the flags above, except a handful of 1–2-function noise
(`-ffp-contract=off` in `TouchInterface.o` and `bameshop.o`, `-fmath-errno` in `fxEmitter.o`, `-fno-stack-protector`
in `WidgetListShop.o`), so there's no sign of per-file overrides. The API level from the binary: it imports `stderr`
(API 23 and later in the unified headers) and no `LIBC_N` symbol (armv7's `LIBC_N` imports are all `__aeabi_*`, which
arm64 doesn't have), and no import is declared only from API 24 on, so 23 vs 24 can't be told apart.

`tools/funcdiff.py` handles AArch64 objects: a relocation masks only the bits it fills (a `bl`'s imm26, an `adrp`'s
page, an `add`/`ldr`'s low 12 bits), and a `b`/`bl` to outside the function with no relocation (the assembler
resolves calls to local functions of the same section itself, so their offsets depend on the sizes in between) is
masked too. That last mask doesn't check the target, so a call to the wrong local function would pass.

**Open:** `CMatrix::SetRotateZOnly` (and the other `SetRotate*`) call `cosf` before `sinf` in the arm64 original and
`sinf` first in ours and on armv7, with the same source lines (`Maths.h:49` then `:48`); with `-fno-math-errno` both
are unchained `FSIN`/`FCOS` libcalls, so the DAG scheduler orders them. No variant above reproduces it.

**Per-architecture conditionals in the original** (same source tree, so arm64 differences go in as the original's
conditionals, not as rewrites). The macro the original tested is unknown; ours test `__aarch64__` (**unconfirmed**):

- `OSWrapper/arch64define.h`: `u_native` (and `s_native`) is `uint32_t` at line 19 in the armv7 DWARF and
  `unsigned long long` at line 25 in the arm64 one.
- `Code/Core/Pools.h`: the same lines name other pool element sizes: `CVehiclePool` is `CPool<CVehicle, CHeli>` on
  armv7 and `CPool<CVehicle, CPlane>` on arm64, `CTaskPool`'s `char[128]` is `char[168]`, `CEventPool`'s `char[68]`
  is `char[88]` (lines 57, 91, 92 in both). Units that use the vehicle pool include `Planes.h` beside `Heli.h`.
- `Code/Core/Arch64Serialize.h`: the save-game `*Serialize` structs; armv7 compiles 18 declarations from it, arm64
  120, so most of it is inside a 64-bit conditional. Not reproduced yet (#1678): the `Save`/`Load`/`Serialize`
  functions of `savegame_overlay.cpp` don't match on arm64.
- The vendored NVIDIA `nv_hhdds.cpp` adds its mip offsets in a pointer-sized integer (`NvOffset`; the arm64 code is a
  64-bit `saddw`), recorded in its patch.

Pointer-to-integer casts in `src/` that arm64 rejects (`cast from pointer to smaller type`) are written with
`u_native` (`uintptr_t` in RenderWare's own core and plugins): `(u_native)p & 3`, `(int32)(u_native)data` where the
arm64 code compares 32 bits, `(u_native)data` where it compares 64 (`SetVehicleAtomicVisibilityCB`,
`RemoveUpgradeCB`). armv7's code is the same either way (`make` stays identical); the spellings themselves are
guesses.

## Checking a match

`tools/funcdiff.py` compares every function in one or more of our objects with the same-named function in the
original:

```sh
python tools/funcdiff.py lib/armeabi-v7a/libGTASA.so build/General.o        # OK / XX per function
python tools/funcdiff.py -q lib/armeabi-v7a/libGTASA.so build/*.o           # only mismatches and the total
python tools/funcdiff.py -v lib/armeabi-v7a/libGTASA.so build/General.o \
    -f _ZN8CGeneral10LimitAngleEf                                          # side-by-side disassembly
```

Bytes covered by relocations in our object (call targets, literal pool entries) are ignored, since the linker fills
them in. Everything else must be identical. The original's function table is cached in `build/.cache`.
