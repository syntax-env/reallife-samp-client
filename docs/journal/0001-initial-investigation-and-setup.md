# 2026-10-18: Initial investigation and setup

**Done**

- Extracted the native libraries from `gtasa-v2.10.apk` into `lib/`.
- Analysed the binaries: compiler, debug info, symbols, types. Details in [binaries.md](binaries.md).
- Set up a devenv shell (`devenv.nix`, `.envrc`) with LLVM, GNU binutils, Ghidra, jadx, apktool and Python
  (`pyelftools`, `capstone`).
- Packaged Android NDK r16b, exposed as `ndk-clang` / `ndk-clang++`. **Corrected later the same day: the NDK is r15c.**
- Wrote the project `README.md` and this `docs/` folder.
- Measured the baseline size of the armv7 target for progress tracking.

**Learned**

- Both `libGTASA.so` builds ship full DWARF v4 and an unstripped symbol table: function names and signatures,
  class layouts with member offsets, enums, source file paths and line tables.
- The compiler is `Android clang version 5.0.300080`. NDK r16b's `AndroidVersion.txt` reports `5.0.300080`, and an
  object compiled with it has an identical `.comment` string, so NDK r16b was taken as confirmed. **Wrong: it was r15c, see the entry above.**
- 715 compile units: 537 game files under `C:\Projects\GTASANew\Code`, 174 from the mobile RenderWare SDK
  (`RWMBR`), plus the OS wrapper and audio glue.
- The armv7 target has ~29.6k functions totalling ~4.25 MB of code. **Wrong count, corrected in the entry above: 17,201 functions, 4,479,254 bytes.**
- Compile flags are not recorded in the binary (clang 5 doesn't store them by default).
- The NDK's prebuilt binaries need `libncurses.so.5` / `libtinfo.so.5`; patched with `autoPatchelfHook`.

**Decided**

- **Match armv7 first**, not arm64: its 32-bit layouts match the PC executable, which is what phase 2 needs.
- **Track progress on [decompilati.onl](https://decompilati.onl)**, with areas mirroring the original source
  directories. See [progress-tracking.md](progress-tracking.md).
- **Game files stay out of version control** (`*.apk`, `*.obb`, `data/`, `lib/` in `.gitignore`).
- Expose the NDK clang under an `ndk-` prefix so it doesn't shadow the host LLVM 21 tools.

**Next**

- Recover the compile flags by matching small leaf functions.
