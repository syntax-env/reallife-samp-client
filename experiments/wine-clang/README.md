# The Windows NDK r15c clang under wine

The original was compiled by the **Windows** NDK r15c's `clang.exe`; we compile with the same release's Linux `clang`
(`ndk-clang`). Same LLVM revision and flags, but a different host build: the Linux one is linked against libc++
(`NEEDED libc++.so`) and glibc, the Windows one was built by mingw-w64 GCC 4.8.3 (libstdc++ inside the executable) and
imports `msvcrt.dll`. This experiment compiles every unit with both and compares the results
(`docs/toolchain.md#the-windows-host`).

**Since 2026-10-31 the build itself compiles with `clang.exe` under wine** (`tools/cc.sh`; it's committed in
`thirdparty/ndk-r15c-windows/llvm/bin/clang.exe`, a `WINE_CLANG` for these tools, with the wine of
the devenv shell). `measure.py` and `bisect.sh` now get the Linux side from `GTASA_CLANG=linux tools/cc.sh`. The
Windows NDK's builtin headers turned out identical to the Linux NDK's (`diff -r`, 2026-10-31).

## Setup

1. The Windows NDK's `clang.exe` and the DLL next to it, from `android-ndk-r15c-windows-x86_64.zip`
   (`toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe` and `libwinpthread-1.dll`; ~55 MB). `tools/zipmember.py`
   fetches single members of a remote zip. Keep it outside the repository (it's downloaded data; never commit it).
   It needs nothing else from the archive: `wcc.sh` points it at the Linux NDK's headers and at the Linux NDK's clang
   builtin headers (`-resource-dir`; the Windows build's `lib64/clang/5.0.300080/include` isn't extracted, assumed
   the same files, **unconfirmed**: compare them if you extract them).
2. Wine (tested with `wine-11.20 (Staging)`, the host's `/usr/bin/wine`; it isn't in the devenv shell). Use a
   prefix of your own: `export WINEPREFIX=$scratch/wineprefix`. The first run creates it (~10 s). Under the Bash
   tool's sandbox wine dies with "Bad system call"; run it unsandboxed.
3. In the dev shell (`direnv exec .`, or `direnv export bash` sourced, keeping `/usr/bin` on `PATH`), with `make`
   run once (for `build/units.mk`):

   ```sh
   export WINE_CLANG=/path/to/windows-x86_64/bin/clang.exe WINEPREFIX=... WINE_TMP=$scratch/t
   experiments/wine-clang/wcc.sh --c++ src/Code/Maths/EulerAng.cpp out.o -Isrc   # tools/cc.sh's arguments
   ```

`WINE_TMP` is a short directory for the output: `clang.exe` fails with `unable to open output file ...: 'Invalid
argument'` when the output path (plus the suffix of its temporary file) is longer than Windows' 260-character
`MAX_PATH`, which scratch paths easily are.

## Tools

| File | Use |
|---|---|
| `wcc.sh [--lib] [--c\|--c++] SRC OUT [flags]` | `tools/cc.sh` with `clang.exe` under wine: the same flags, the Linux NDK's headers through wine's `Z:` drive |
| `measure.py OUTDIR [OBJECT...] [-j 12]` | Compile units (all with a `src/` or `wip/` source by default, from `build/units.mk`) with both compilers; compare the two objects (bytes and relocations of every allocated section) and each function with the original (`tools/funcdiff.py`'s test). Writes `functions.tsv` and `objects.tsv` |
| `bisect.sh OUTDIR LO HI [--c++] SRC [flags]` | Binary search `-mllvm -opt-bisect-limit` for the first pass after which the two compilers' IR (with use-list orders, `-Xclang -emit-llvm-uselists`; metadata numbering ignored) differs |

`clang.exe` is deterministic (three runs, identical objects) and about 2.5 times slower in wall time than
`ndk-clang` (2.4 s against 1.0 s for `Automobile.cpp`); all 627 units with both compilers take 2 minutes at `-j 12`.

## What it measured (2026-10-31, `main` at 40f20f5; the six units 0c3e56e changed measured again there, identical)

All 627 units with a source (537 under `src/`, 90 `wip/` drafts):

- **625 build identical** with both compilers: every allocated section's bytes and every relocation. That includes
  every `src/` unit, so the 80 functions of `config/nonmatching.csv` that don't match (82 rows; 2 are stale, below)
  get exactly the same code from `clang.exe`: none of them is a host difference.
- **2 differ**, both `wip/` drafts, both through **use-list order**:
  - `Automobile.cpp`: `clang.exe` matches all 133 functions (`ndk-clang` 130): `UpdateWheelMatrix`, and
    `NitrousControl`/`SetupDamageAfterLoad` whose tail-call offsets follow from its size. This is the case the
    MSVC-style `qsort` preload (`experiments/host-qsort/`) also fixes, so the host's `qsort` (LLVM's
    `array_pod_sort`) is confirmed as one cause.
  - `TaskCarAccessories.cpp`: `CTaskComplexGoToCarDoorAndStandStill::CreateFirstSubTask` is 660 bytes from
    `clang.exe`, the original's size and code except the order of two literal-pool entries (the loads at `+0xe0`
    and `+0x1e2`), against 444 from `ndk-clang` (the draft comment's "sinks all fifteen returns into one call").
    The `qsort` preload doesn't change it. `bisect.sh`: the IR and use-list orders are identical up to the first
    SROA on the function (pass 35), after which the use list of `pPed` (`%1`, 29 uses) is in a different order;
    the first InstCombine (pass 1831) then walks `pPed`'s users with `isKnownNonNullFromDominatingCondition`, which
    stops after 20 (`DomConditionsMaxUses`), so it marks the calls' `pPed` arguments `nonnull` on Linux and not on
    Windows, and SimplifyCFG sinks the returns differently. The likely cause (**unconfirmed**) is `std::sort`:
    SROA sorts its alloca slices with `std::sort`, and every load of `pPed`'s slot is an equal slice (offset 0,
    size 4), so their order after the sort is whatever the host's C++ library's unstable sort leaves: libc++'s on
    Linux, libstdc++ 4.8's on Windows. That's inlined template code in each `clang` binary, so no preload can
    change it.
- Function totals: 18323 of 19006 match with `ndk-clang`, 18326 with `clang.exe` (`wip/` drafts: 7202 against 7205
  of 7797).
- Side finding: two `config/nonmatching.csv` rows match from source with both compilers today
  (`CTaskComplexExtinguishFires::ControlSubTask` in `TaskThreatResponse.o`, `CWidgetList::OnInitialTouch` in
  `WidgetList.o`): stale rows.

Wine's `msvcrt.dll` is Wine's own (builtin) implementation, not Microsoft's; that its `qsort` orders equal records as
the original's host did is shown only by `UpdateWheelMatrix` matching (**unconfirmed** in general).
