# gtasa-android

[![Decompiled](https://decompilati.onl/badge/grand-theft-auto-san-andreas-android-v2-10.svg)](https://decompilati.onl/projects/grand-theft-auto-san-andreas-android-v2-10)
[![Matching](https://decompilati.onl/badge/grand-theft-auto-san-andreas-android-v2-10/matching.svg)](https://decompilati.onl/projects/grand-theft-auto-san-andreas-android-v2-10)
[![Functions](https://decompilati.onl/badge/grand-theft-auto-san-andreas-android-v2-10/functions.svg)](https://decompilati.onl/projects/grand-theft-auto-san-andreas-android-v2-10)
[![Linked](https://decompilati.onl/badge/grand-theft-auto-san-andreas-android-v2-10/linked.svg)](https://decompilati.onl/projects/grand-theft-auto-san-andreas-android-v2-10)

A reverse engineering project for the Android version of Grand Theft Auto: San Andreas (v2.10).

## Goals

1. **Matching build of the Android binary.** Rebuild `libGTASA.so` from reconstructed C++ source, using the
   original compiler, so that the generated code matches the shipped binary function by function.
2. **PC build.** Compare the matched source against the PC version of the game and use it to produce a build
   that runs on PC.

## Why the Android version

The Android release ships `libGTASA.so` with **full DWARF debug info and an unstripped symbol table**, which the
PC executable does not. That gives us, for free:

- every function's name, signature, parameters and local variables
- complete class/struct/union/enum definitions with member names and offsets
  (e.g. `CPed` is `0x7A4` bytes on armv7, `0x988` on arm64)
- the original source file layout (`C:\Projects\GTASANew\Code\...`): 537 game source files, plus 174 files from the
  mobile RenderWare SDK (`RWMBR`) and an OS wrapper layer
- line tables mapping code back to source lines

## Target binaries

Taken from `gtasa-v2.10.apk`:

| File | Arch | Notes |
|---|---|---|
| `lib/armeabi-v7a/libGTASA.so` | ARMv7-A, Thumb-2, VFPv3, NEON | **Primary matching target.** 32-bit like the PC exe, so struct layouts carry over |
| `lib/arm64-v8a/libGTASA.so` | AArch64 | Same code, easier to read, different layouts |
| `libSCAnd.so` | both | Rockstar Social Club SDK |
| `libOpenAL32.so` / `libOpenAL64.so` | both | OpenAL Soft |
| `libImmEmulatorJ.so` | armv7 | Immersion haptics, stripped |

Game assets live in the OBBs (`data/oob/com.rockstargames.gtasa/`), which contain no code.

### Original toolchain

| | |
|---|---|
| Compiler | `Android clang version 5.0.300080 (based on LLVM 5.0.300080)` |
| NDK | r15c (`15.2.4203891`), from NVIDIA's NVPACK |
| C++ runtime | system `libstdc++` (not libc++) |
| Debug info | DWARF v4 |
| Build type | optimized release build with `-g` |

The exact compile flags are not recorded in the binary and still need to be recovered (see below).

## Getting started

The environment is managed with [devenv](https://devenv.sh) and loaded automatically through direnv:

```sh
direnv allow
```

Without direnv, run `devenv shell`. If devenv isn't installed, `.envrc` fetches it from nixpkgs.

The shell provides:

- `wine`, which `tools/cc.sh` runs the original compiler under: the Windows NDK r15c's `clang.exe`, committed in
  `thirdparty/ndk-r15c-windows/` with the other third-party files the build needs, so nothing else is downloaded
  (`docs/toolchain.md#the-windows-host`, `docs/third-party.md#vendored-copies`)
- `ndk-clang` / `ndk-clang++`: the same compiler's Linux build, from NDK r15c (`GTASA_CLANG=linux tools/cc.sh`).
  Named with a prefix so they don't shadow the host LLVM. `$ANDROID_NDK_HOME` points at the NDK, and its GCC 4.9 binutils (`arm-linux-androideabi-*`,
  `aarch64-linux-android-*`) are on `PATH`
- `llvm-dwarfdump`, `llvm-objdump`, `llvm-readelf` and the rest of LLVM, plus GNU binutils
- Ghidra, jadx (for `classes.dex`) and apktool
- Python with `pyelftools` and `capstone`

### Game files

The game files are copyrighted and are **not** part of this repository, and **the build doesn't need them**:
`make` and `make ARCH=arm64` build `build/libGTASA.so` and `build/arm64/libGTASA.so` from `src/`, `thirdparty/` and the
original's debug info and symbols (no code or data) committed under `orig/`, and check them against the originals'
SHA-256 (`orig/originals.txt`). The result is byte-identical to the original, so the inspection commands below work
on `build/libGTASA.so` as well. To play the game, or to compare with the original directly, provide your own copy:

```
gtasa-v2.10.apk
data/oob/com.rockstargames.gtasa/main.8.com.rockstargames.gtasa.obb
data/oob/com.rockstargames.gtasa/patch.8.com.rockstargames.gtasa.obb
```

Extract the native libraries with:

```sh
unzip gtasa-v2.10.apk 'lib/*'
```

### Compiling for the target

Example of compiling a translation unit for armv7 the way the NDK does:

```sh
ndk-clang++ -target armv7-none-linux-androideabi -mthumb -O2 -fpic \
  --sysroot=$ANDROID_NDK_HOME/sysroot \
  -isystem $ANDROID_NDK_HOME/sysroot/usr/include/arm-linux-androideabi \
  -gcc-toolchain $ANDROID_NDK_HOME/toolchains/arm-linux-androideabi-4.9/prebuilt/linux-x86_64 \
  -c file.cpp -o file.o
```

These flags are a starting point, not the confirmed originals.

### Inspecting the original

```sh
# dump a class definition with members and offsets
llvm-dwarfdump --name=CPed --show-children lib/armeabi-v7a/libGTASA.so

# list the original source files
llvm-dwarfdump --debug-info lib/armeabi-v7a/libGTASA.so | grep -A3 DW_AT_producer | grep DW_AT_name
```

## Documentation

Findings, plans and progress are documented in [`docs/`](docs/README.md):

- [Contributing with agents](docs/contributing-with-agents.md): setup, good first tasks, running and verifying a
  Claude Code agent on a chunk
- [Workflow](docs/workflow.md): chunks, claims, pull requests and CI; [Decompiling](docs/decompiling.md): how to make
  a unit match, with the table of symptoms and fixes
- [Roadmap](docs/roadmap.md): phases, milestones and their status
- [Journal](docs/journal/): dated log of work done and decisions, one file per entry
- [Progress tracking](docs/progress-tracking.md): how progress is measured and reported to
  [decompilati.onl](https://decompilati.onl)
- [Binaries](docs/binaries.md) and [Toolchain](docs/toolchain.md): reference material

## Notes on the PC port

Most of the game logic should be shared between the two versions. The major differences on Android are:

- **Renderer:** RWMBR, a mobile RenderWare build on OpenGL ES 2, instead of RenderWare 3.6 on Direct3D 9. Keeping
  RWMBR running on desktop OpenGL is probably cheaper than recreating the D3D9 renderer.
- **Input/UI:** touch widgets (`FrontEnd/Widget*`) and HID mappings.
- **Platform layer:** OS wrapper (`OSWrapper`), OpenAL audio, JNI glue.

Projects such as [gta-reversed](https://github.com/gta-reversed/gta-reversed-modern) and
[re3](https://github.com/halpz/re3) are useful references for PC behaviour.

## Licence

This repository is licensed under the [GNU General Public License v3.0](LICENSE). The vendored third-party code under
[`thirdparty/`](thirdparty/) keeps its own licences; each copy's `VENDOR.md` names it. No game files are included:
you need your own copy of the game (see [Getting started](#getting-started)).
