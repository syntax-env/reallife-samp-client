# 2026-10-30: OSWrapperInt.cpp, the OS wrapper unity build, drafted (419/455)

Chunk #32. One session with five helper agents, each taking a group of files.

## Done

- `wip/Code/Android/OSWrapperInt.cpp` is the draft of the OS wrapper's unity build. It `#include`s 36 per-file
  sources at their original paths under `wip/OSWrapper/` (`OS_AND/AND*.cpp`, `OS_BASE/LIB/LIB*.cpp`,
  `OS_AND/BUILD/jnilibs/{immersion,nv_*,war_*}/...`).
  - The order of the includes comes from the code: the DWARF's `decl_file` of each function, by address.
  - A function called before its definition sits where it's first called, because clang creates the LLVM function
    at the first reference, so the order of the definitions is what matters.
- 419 of the unit's 455 functions match, the static initialiser and both array destructors among them.
  - Platform went from 56 to 47,822 matching bytes (of 70,496).
  - The draft's first comment lists what's left. In short: the empty third-party NVIDIA files, about 11 functions
    whose code generation still differs, and 2 FAKEMATCHes.
- New headers, written by hand and partial:
  - `nv_event.h`, `nv_file.h`, `nv_apk_file.h`, `nv_util.h`, `nv_syscaps.h`, `nv_thread.h`
  - `war_billing.h`, `war_gamepad.h`, `war_media.h`, `war_game_service.h`, `war_http.h`
  - `OSBilling.h`, `LIBGameService.h`
- Shared OS_BASE headers got small additions (OSFile, OSTime, OSSystem, OSKeyboard, OSEvent, LIBArray, LIBInput,
  LIBZipFile, CUHL, TouchSenseImm). `make` is still identical.

## Learned

- **Layout:** the draft's headers are under `src/OSWrapper/` and are included as `"OSWrapper/..."`.
  - The original found them through include paths: `C:/Projects/OSWrapper`, `OS_BASE/OS`, `OS_BASE/LIB` and
    `OS_AND/BUILD/jnilibs`. The backslash in the file table's directories shows where the include path ends.
  - `tools/configure.py` only gives a draft `-iquote src/<dir> -Isrc`, so relative includes from `wip/OSWrapper/...`
    don't resolve. The includes in `OSWrapperInt.cpp` itself are relative, so they reach `wip/` now and `src/` once
    the unit moves.
- **`-ffinite-math-only` applies to the OS wrapper, confirmed.** `AND_FileUpdate`'s select between two doubles is
  `vcmpe.f64` + `it le` in the original; without the flag clang emits `it ls`. The unit's IR also has `fcmp nnan
  ninf`. `docs/toolchain.md` is updated.
- **Calls to local functions only match once the whole layout matches.** A call to a local (static) function in the
  unit, or a PC-relative literal holding its address, is resolved by the assembler, so funcdiff compares the
  distance itself.
  - The third-party NVIDIA files (nv_hhdds, nv_math, ...: about 24 KB, not counted) sit between nv_event and its
    callers' targets. About 20 counted functions are blocked by them although their code is right.
- **Partial compiles mislead about strings.** LLVM's constant promotion puts a small string literal into a
  function's literal pool only when no other function uses it, so a partial compile promotes strings the full unit
  shares (WarBillingInit's strings are also used by NVEventJNIInit, which inlines it). Judge string-heavy functions
  in the full unity compile.
- **Generated name suffixes:** `__cxx_global_array_dtor.42` counts the internal names created before it, mostly
  distinct string literals. Two guessed mutex names had to go (`docs/symptoms/`).
- **The JNI-exception macro logs `__LINE__`.** war_game_service.cpp's functions sit at their DWARF lines with `//`
  padding, because clang-format collapses blank lines. Its helper regenerated the file with a script; adding or
  removing a line there changes the code.
- **Bugs in the original, kept on purpose:**
  - NVIDIA's queue `insert()` spins forever when two sacred events are at the head (a literal `b .`).
  - `AND_FileRename` ignores `overWrite`.
  - `OS_GetDateTime` computes centiseconds as `tm_sec / 100`.
  - `AND_VibratePhone` calls `s_ConvertToBitmap`.
- Helpers' details are in each file's TODO comments. New symptoms: `docs/symptoms/` (generated name suffix, static
  initialiser member order, `new[]` with an int size, jboolean results stored raw).

## Decided

- Every `war_*` JNI wrapper follows the DWARF's inlined chain: `GetThiz()` → `NVEventGetPlatformAppHandle()`, or
  `s_event_globalThiz` directly where no inline is recorded.
- Two FAKEMATCHes are left, with comments: ProcessEvents' case order in ANDMain.cpp, and TouchSense::run's loop in
  TouchSenseImm.cpp. Creating their cleanup issues was refused in this session, so the PR description carries the
  proposed text.

## Next

- Decompile the third-party NVIDIA helpers (the samples pack's copies are a guide, not a source: decompile from the
  binary). Once their sizes match, about 20 more counted functions should match without changes.
- The codegen mismatches listed in the draft's first comment, then the FAKEMATCH cleanups.
