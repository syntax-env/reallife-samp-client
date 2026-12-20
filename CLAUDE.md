# Notes for agents

Reverse engineering GTA: San Andreas for Android (v2.10). **Goal 1:** a byte-matching rebuild of
`lib/armeabi-v7a/libGTASA.so`. **Goal 2:** use that source to produce a PC build. Background in `README.md`.

## Read first

1. `docs/roadmap.md`: what's done, what's next.
2. The newest entries in `docs/journal/` (one file each, newest last: `ls docs/journal | tail`): what the last
   sessions did, learned and decided.
3. New contributors working with agents: [`docs/contributing-with-agents.md`](docs/contributing-with-agents.md)
   (setup, what to pick, running and verifying an agent).
4. The reference docs as needed: `docs/toolchain.md` (compiler, flags), `docs/binaries.md` (what's in the binary),
   `docs/third-party.md` (bundled libraries), `docs/headers.md` (headers generated from DWARF),
   `docs/source-layout.md` (source tree, units, the original link), `docs/workflow.md` (chunks, issues, PRs),
   `docs/decompiling.md` (the playbook for decompiling a unit; the `decompile-unit` skill in `.claude/skills/`),
   `docs/progress-tracking.md` (how progress is measured).

## Where things stand

- **Compiler:** Android clang 5.0.300080 from **NDK r15c** (not r16b, which reports the same version string; the
  DWARF paths say `android-ndk-r15c`), its **Windows build**: `tools/cc.sh` runs the Windows NDK's `clang.exe` under
  wine, as the original was compiled on Windows (user decision, 2026-10-31). The Linux build (`ndk-clang`) differs
  only where LLVM's result depends on the host's unstable sorts (`msvcrt`'s `qsort`, libstdc++'s `std::sort`):
  `Automobile.cpp`'s `UpdateWheelMatrix` and `TaskCarAccessories.cpp`'s `CTaskComplexGoToCarDoorAndStandStill::
  CreateFirstSubTask` need `clang.exe` (`docs/toolchain.md#the-windows-host`).
- **Flags are recovered** (`docs/toolchain.md#compile-flags`) and baked into `tools/cc.sh`. Game code and
  RenderWare use `-ffinite-math-only`, zlib and libjpeg don't (`tools/cc.sh --lib`; libpng, mpg123 and OpenAL Soft do, their
  `config/thirdparty.csv` rows add it). C++ compiles get libc++'s
  include paths (`docs/toolchain.md`). Everything gets
  `-fno-math-errno` (confirmed for mpg123 and OpenAL Soft, which call libm) and API 24's headers
  (`-D__ANDROID_API__=24`).
- **Matching so far:** zlib 1.1.3 75/75 functions, libjpeg 6b 189/189 (with three game changes), libpng 1.6.34 438/438
  (unmodified), mpg123 1.13.3 272/272 (unity build, with 1.25.3's `layer3.c`), OpenAL Soft 1.15.1 424/424 (unity
  build `Code/Android/OpenALSoftInt.c`, Apportable's backend and the game's changes; its `alConfigMob.c` decompiled
  in `src/` and counted), and flag samples in `experiments/flags/`:
  `CGeneral` angle helpers, `CMatrix`/`CVector`, `CTaskSimpleNone` (vtables), RenderWare `RwBBox*` and OS wrapper
  mutexes/semaphores/files (47/49 game-side functions).
- **Headers from DWARF:** `tools/dwarf2h.py` generates them into `build/dwarf-headers/` (not committed); 99% compile
  on their own, all but one layout check passes, and template definitions are rebuilt from their instances (all 101
  instances match). Inline bodies and macros aren't in DWARF.
  **They're a reference for hand-curated source headers**, not the source headers themselves (user decision).
- **Source layout and build (decided):** the source tree mirrors the original; the build splits the original into one
  piece per original object and relinks everything, staying byte-identical while code is decompiled; a Makefile
  drives it. `config/units.csv` (from `tools/units.py`) lists the 734 objects in link order with their sources and
  code ranges. See `docs/source-layout.md`.
- **The relink is byte-identical, whole file:** `tools/split.py` writes the original as 715 ELF objects (one per
  original object, split into its original input sections, with its DWARF slices and symbols) and relinks them with
  ld.bfd into a `libGTASA.so` identical to the original, DWARF and `.symtab` included
  (`docs/source-layout.md#the-relink`). It links the Windows NDK's `libgcc.a` (committed in `thirdparty/`).
- **The build:** `direnv exec . make` builds `build/libGTASA.so` (each unit from `src/<source>` if that exists, else
  from its piece; third-party units `config/thirdparty.csv` maps, all five libraries with source (zlib, libjpeg, libpng, mpg123 and OpenAL Soft), from their upstream copies under
  `thirdparty/`, not counted in progress) and checks it against the original's SHA-256 (`orig/originals.txt`,
  `docs/source-layout.md#the-build`).
- **No game files needed** (since 2026-11-30): what the build took from the original is committed under `orig/`
  (`tools/orig.py`): `orig/<arch>/pieces.tar.zst` (the pieces with their DWARF slices, symbols and section headers
  but no code or data, `zstd -19`, 13.5 MB armv7, 11.4 MB arm64), `orig/<arch>/<library>.txt` (the link's
  `libSCAnd.so`, `libOpenAL32.so`/`libOpenAL64.so` and `libImmEmulatorJ.so` as text, written as stub shared objects
  at build time) and `orig/originals.txt`. `make split` unpacks them into `build/split` (`build/arm64/split`).
  `make orig-data [ARCH=arm64]` (the maintainer's, with `lib/`) rewrites them from the original via `tools/split.py`
  into `build/orig-split/<arch>`. With `lib/` the build is the same; on a mismatch it also diffs sections and
  functions. An identical `build/libGTASA.so` is the original, so the tools that take `lib/.../libGTASA.so` take it.
- **Every unit with game code is decompiled** (since 2026-11-05): all chunk issues (#7–#200) are closed, `wip/`,
  `config/nonmatching.csv` and `config/nonmatching-arm64.csv` are empty, and both builds link every unit with code
  from `src/` (the rest are third-party copies under `thirdparty/`, the NDK's runtime objects and units with no
  code). What's left is making the source say what the original said: the `Clean up for intent` and
  `Name constants` issues (one each per chunk) and the FAKEMATCH `cleanup` issues (`docs/workflow.md`).
- **Decompiled units** are the sources under `src/` (`find src -name '*.c*'`); they build into the byte-identical
  library (compiled, then given their pieces' debug info by `tools/graft.py`; the pieces carry COMDAT groups, so
  inline copies are discarded as in the original). Progress: `make report` (and decompilati.onl's badges in
  `README.md`). `wip/` is gone (empty since 2026-11-05; the build stopped compiling drafts on 2026-11-30). Headers under `src/` are hand-written and partial. Header chunks: maths (#1) and RenderWare types (#2)
  done; the entity hierarchy (#3), core systems (#4), tasks and events (#5) and audio (#6) have all their inline
  bodies (the headers #5 pulled in only partly), most confirmed through reproduced users or out-of-line copies
  (`docs/headers.md`).
- **Progress reporting:** `make report` writes `build/report.json` (`tools/report.py`, with the identical build as
  the reference). CI (`.github/workflows/ci.yml`) builds `main` and uploads it as the `armv7_report` artifact for
  decompilati.onl's GitHub App. Live on decompilati.onl as
  `grand-theft-auto-san-andreas-android-v2-10`; the badges are in `README.md` (`docs/progress-tracking.md`). A
  second version, `arm64` (`make report-arm64`, artifact `arm64_report`, also posted by `tools/post-reports.sh`),
  counts the units the arm64 build links from source whole (and linked) when that build is identical, the others
  per function against the arm64 build (or `lib/arm64-v8a/libGTASA.so`); the dashboard's artifact setting must be `*` (or list both) for
  the GitHub App to import it.
- **CI** is one workflow, `.github/workflows/ci.yml`, on `pull_request` (forks' too), pushes to `main` and
  `workflow_dispatch`, with no secrets and `contents: read`: two jobs on `ubuntu-24.04`, **`armv7`** (`tools/format.sh
  --check`, then `make report`) and **`arm64`** (`make ARCH=arm64`, on `main` then `make report-arm64`), each a clean
  build checked against the hash. Their check runs are a pull request's two checks, and what it needs to merge; on
  `main` they upload `armv7_report` and `arm64_report`. CI runs the pull request's own tools and `orig/`, so changes
  outside `src/` need review (`.github/CODEOWNERS`, `docs/workflow.md#ci`). Locally the same checks are `make`, `make
  ARCH=arm64` and `tools/format.sh --check`.
- **arm64 (#1677, #1680):** every unit with a source compiles for arm64 with the original's compiler: `make compile
  ARCH=arm64` (`tools/cc.sh --arch arm64`: armv7's flags plus `-ffp-contract=fast`, measured over the whole tree,
  `docs/toolchain.md#arm64-flags`); `make diff ARCH=arm64` or `tools/funcdiff.py lib/arm64-v8a/libGTASA.so --counts
  build/arm64/decompiled.txt` counts what matches `lib/arm64-v8a`. **The arm64 relink is byte-identical too**
  (`tools/split64.py`, through `tools/split.py lib/arm64-v8a/libGTASA.so`; `docs/source-layout.md#the-arm64-relink`),
  and `make ARCH=arm64` builds `build/arm64/libGTASA.so` identical to the original from the arm64 pieces and the
  units that link from source: every unit with an arm64 object but those `config/nonmatching-arm64.csv` lists
  (whole units, from their pieces; `tools/arm64link.py --write` finds them by linking each unit alone). Both builds
  come from the same source tree: arm64 differences go in as the original's per-architecture conditionals
  (`u_native`, `Pools.h`'s pool sizes, `Arch64Serialize.h`; `#if defined(__aarch64__)`, the original's macro
  unconfirmed), and armv7's `make` must stay identical. A change that breaks an arm64 unit shows in `make ARCH=arm64`
  (CI's `arm64` job runs it on pull requests): rerun `tools/arm64link.py --write`.
- **Linux port:** a native i386 build under `port/linux` (SDL2, the game's GLES2 renderer, system OpenAL), from the
  same `src/`, which it doesn't edit; see its README. The Windows PC port isn't started. The 1.0 executable was built with Visual Studio .NET 2002 RTM (`cl` 13.00.9466,
  `link` 7.00.9466, no service pack; `docs/toolchain.md`).
- **Next steps** (from the roadmap and journal):
  1. Work through the intent and naming issues (`docs/workflow.md`'s Naming and Intent sections): names from the
     DWARF (each unit's enums and named constants against the original's compile unit; see the gotcha on enums
     below), then a line-by-line read for accessors, types, control flow and comments, with bytes and DWARF unchanged.
  2. The remaining FAKEMATCH `cleanup` issues: most have had several passes; new results now come from the compiler
     traces on both targets (`tools/cc-debug.sh --arch arm64`, the exact arm64 IR round trip, `docs/decompiling.md`
     §5), or from the maintainer accepting a shape as the original's.
  3. Phase 2 (`docs/roadmap.md`): the Linux port in `port/linux`.
  4. Small open flag questions: a virtual call site. (`-ffinite-math-only` on the OS wrapper and C++14 are
     confirmed, `docs/toolchain.md`; mpg123 and OpenAL Soft, which call libm, were built with the game's
     `-ffinite-math-only` and `-fno-math-errno`: 272/272 and 424/424, against 268/272 and 321/424 with
     `-fmath-errno`, `docs/toolchain.md#compile-flags`.)

## Environment

- The machine is **NixOS**. Tools come from the devenv shell (`devenv.nix`); there's no system `python3`, `unzip`,
  `file` or `llvm-dwarfdump`.
- Run commands through direnv so they get the shell: `direnv exec . <command>`. Its first lines of output are devenv
  noise; filter with `grep -v -E 'devenv|direnv'`. `.envrc` fetches devenv from nixpkgs if it isn't installed.
- The shell sets `LC_ALL=C` (the user's locale is Spanish, which localises `readelf` output).
- The original compiler is the Windows NDK r15c `clang.exe`, which `tools/cc.sh` runs under the shell's `wine`
  (11.0, pinned) from `thirdparty/ndk-r15c-windows/llvm/` (committed), with its
  own prefix in `build/wine`. `GTASA_CLANG=linux` makes `tools/cc.sh` use the Linux build, `ndk-clang` /
  `ndk-clang++` (faster, no wine; `Automobile.cpp` then misses 3 functions, `TaskCarAccessories.cpp` 1). For LLVM's `-debug-only` traces, the
  optional assertions-enabled build of the same compiler (`tools/build-debug-clang.sh`, then `tools/cc-debug.sh`; no
  wine, runs in the sandbox; ARM and AArch64, with LLVM's `opt` and `llc`, which `tools/cc.sh --arch arm64 --ir`
  needs: rerun the script after it changes). Plain `clang`
  is host LLVM 21, for inspection only. `$ANDROID_NDK_HOME` points at NDK r15c (the sysroot and libc++ headers both
  builds use).
- **Wine needs Unix sockets**: Claude Code's Bash sandbox blocks them (seccomp: `wineserver: socket: Operation not
  permitted` or "Bad system call"), so anything that compiles (`make`, `tools/cc.sh`) runs
  outside it.
- **Game files aren't in version control** and must stay out: `gtasa-v2.10.apk`, `data/oob/*.obb`, and `lib/`
  (native libraries extracted from the APK; optional: the build doesn't need them). Everything under `build/` is
  generated. The original's debug info and symbols (no code or data) are in version control under `orig/`. Third-party sources and the
  Windows NDK binaries the build needs **are** in version control, under `thirdparty/` (nothing to fetch).
- **CI** uses `nix/ci-shell.nix` (devenv's build tools without Ghidra and the like, same nixpkgs pin): `nix-shell
  nix/ci-shell.nix --run make`. Keep it in step with `devenv.nix`. Its format check uses `nix/format-shell.nix`
  (clang-format on the same pin).
- **Formatting:** run `tools/format.sh` before committing changes under `src/`; CI's `armv7` job checks it
  (`docs/workflow.md#formatting`).
- Git repo: `git@github.com:Almamu/gtasa-android-matching.git` (public, GPLv3: `LICENSE`), branch `main`. Commit or push only when the user asks. The user's global gitignore excludes `.envrc`; it's force-added here, keep it tracked.

## Tools

| Tool | Use |
|---|---|
| `tools/cc.sh [--arch armv7\|arm64] [--lib] [--c\|--c++\|--ir] src out.o` | Compile with the original compiler (`clang.exe` under wine) and flags; `GTASA_CLANG=linux` for `ndk-clang`; `--arch arm64` (or `GTASA_ARCH=arm64`) for `lib/arm64-v8a`'s target and flags; `--ir` compiles a `.ll` (add `-Xclang -disable-llvm-passes` for code generation only; `docs/decompiling.md` §5); `--arch arm64 --ir` runs `tools/build-debug-clang.sh`'s `opt` and `llc` instead, as `clang -x ir` drops `-ffp-contract=fast` (no `fmadd`/`fmsub` fusion): an exact round trip, both ways (`GTASA_IR_CLANG=1` for clang) |
| `tools/format.sh [--check] [FILE...]` | Format `src/` and `wip/` with `.clang-format` (only whitespace changes); `--check` lists what isn't formatted, as CI does |
| `tools/funcdiff.py lib/armeabi-v7a/libGTASA.so a.o [b.o ...] [-q] [-v] [-f mangled_name] [--counts LIST]` | Compare our functions with the original, ignoring bytes the linker fills in. `-v` shows a side-by-side disassembly. Given `lib/arm64-v8a/libGTASA.so`, it compares arm64 objects (only each AArch64 relocation's field masked, a `b`/`bl` leaving the function masked, ld's erratum 843419 veneers undone). `--counts LIST` prints each object's function, matching and not-in-the-original counts as CSV and the total. A static initializer named after another file (a scratch copy compiled as `foo_v2.cpp`) is compared with the original unit's (`... as _GLOBAL__sub_I_foo.cpp`), on arm64 too |
| `tools/verify-thirdparty.sh` | Rebuild the committed zlib, libjpeg, libpng, mpg123 and OpenAL Soft (`thirdparty/`) with the original flags and diff them. Expect 75/75, 189/189, 438/438, 272/272 and 424/424 (calls to another function only show in `make`). (NVIDIA's Tegra helpers, also in `thirdparty/`, are checked in the OS wrapper's unity build: 84/84 there) |
| `tools/vendor-thirdparty.sh [--ndk] [--update]` | Maintenance only (the build downloads nothing): re-create `thirdparty/` from upstream into `build/vendor` (every sha256 checked, `thirdparty/patches/` applied) and diff it with the committed copies; `--ndk` also re-downloads the NDK binaries, `--update` writes over `thirdparty/` (`docs/third-party.md#vendored-copies`) |
| `tools/cu_coverage.py lib/armeabi-v7a/libGTASA.so` | Assign every function to its DWARF compile unit (TSV). Takes minutes |
| `tools/elfmodel.py lib/armeabi-v7a/libGTASA.so` | Model of the original for splitting (sections, symbols, which object owns each address, calls, GOT references); cached in `build/.cache`. Loads `lib/arm64-v8a/libGTASA.so` too (`config/units-arm64.csv`, RELA relocations, the AArch64 PLT; cached as `elfmodel-arm64-*`) for the per-function tools; data ownership and GOT scans stay armv7's (`tools/split64.py` models the arm64 split) |
| `make` (in the devenv shell) | Build `build/libGTASA.so` from `src/` and the pieces, compare with the original (on a mismatch, also per decompiled unit). `make diff` checks the compiled units' functions (decompiled and third-party); `make split`, `make clean`. `make compile ARCH=arm64` compiles the same units for arm64 into `build/arm64/cc`, `make diff ARCH=arm64` compares them with `lib/arm64-v8a` |
| `tools/orig.py unpack\|check\|pack --arch armv7\|arm64 ...` | The committed original's data (`orig/`): `unpack` writes the pieces, stub libraries and `link.sh` into `build/split` (`make split`), `check LIBRARY` compares with `orig/originals.txt` (`make`'s last step), `pack SPLIT` rewrites `orig/<arch>` from `tools/split.py`'s pieces and `lib/` (`make orig-data`); `stub-dump`/`stub-write` for one library |
| `tools/chunks.py [--naming \| --intent \| --arm64] [--show ID] [--create] [--update]` | The chunk plan (`config/chunks.csv`): header chunks, then units by directory up to ~20 KB of code; `--create` opens the missing GitHub issues. `--naming`: the chunks' naming issues (magic numbers to name); `--intent`: their intent issues (code made to say what it means, bytes unchanged); both created once a chunk has a decompiled unit. `--arm64`: the chunks' arm64 issues (`Match on arm64: ...`), for chunks with a unit in `config/nonmatching-arm64.csv` and third-party libraries (`config/thirdparty.csv`'s `arm64_issue`), after `make report-arm64`; `--update` rewrites their bodies. See `docs/workflow.md` |
| `make report` / `tools/report.py lib/armeabi-v7a/libGTASA.so -o build/report.json [--format native] --summary` | The decompilati.onl progress report, in objdiff's format (what its GitHub App imports) or the site's own: functions by size, per area, matching when their unit builds from `src/` (only valid after `make` is identical) |
| `make report-arm64` / `tools/report.py lib/arm64-v8a/libGTASA.so [-o build/arm64/report.json] [--objects build/arm64/cc] [--linked build/arm64/linked.txt]` | The `arm64` version's report: the same units and areas from the arm64 binary (functions to units through its DWARF compile units), matching per function against the arm64 objects in `build/arm64/cc`, which `make report-arm64` compiles first (`make compile ARCH=arm64`); the units `make ARCH=arm64` links from source count whole and linked when that build is identical (`docs/progress-tracking.md#arm64`) |
| `make ARCH=arm64` | The arm64 build: `build/arm64/libGTASA.so` from the arm64 pieces (`build/arm64/split`, `make split ARCH=arm64`) and the units linked from source (`build/arm64/linked.txt`), compared with `lib/arm64-v8a/libGTASA.so` (`docs/source-layout.md#the-arm64-build`) |
| `tools/split.py lib/arm64-v8a/libGTASA.so [-o build/arm64/split] --link --compare` | The arm64 split and relink (`tools/split64.py`, ELF64 read by `tools/elf64.py`, written by `tools/elfwriter.py`'s ELF64 mode): one piece per original object from its own FILE and numbered mapping symbols, mergeable constant pools and strings again, padded to the original's section counts (the erratum veneers' names); ~15 s, cached in `build/.cache/elfmodel64-*` |
| `tools/arm64link.py [OBJECT...] [-j N] [--write]` | Run `make compile ARCH=arm64` first: `make ARCH=arm64` leaves listed units' objects stale. If it blames units that match every function, its pieces are stale too: `rm build/arm64/split/.stamp; make split ARCH=arm64`. Link each arm64 unit alone from source (grafted, the rest pieces) and compare with the original: which units the arm64 build can link; `--write` rewrites `config/nonmatching-arm64.csv` with the others (needs `make split ARCH=arm64` and `make compile ARCH=arm64`; about a minute) |
| `tools/units.py lib/arm64-v8a/libGTASA.so` | Regenerate `config/units-arm64.csv`: `config/units.csv`'s objects with their arm64 code ranges, link order checked against the arm64 `.debug_info` |
| `tools/configure.py` | Write `build/units.mk`, the Makefile's per-unit rules (run by `make`; `make compile` only compiles, without the original) |
| `tools/post-reports.sh [-n]` | Post decompilati.onl reports for `main`'s commits CI didn't report (API key in `~/.config/gtadecomp-key`), built in a worktree; the fallback while Actions can't run (`docs/progress-tracking.md`) |
| `tools/graft.py compiled.o piece.o out.o [--from-piece MANGLED]` | Give a compiled unit its piece's debug info (run by `make` for units under `src/`); `--from-piece` takes a same-size function that doesn't match yet from the original (`config/nonmatching.csv`). arm64 objects too (the piece's FILE symbol and section count, mapping symbols renamed after the original's; no `--from-piece` yet) |
| `tools/split.py lib/armeabi-v7a/libGTASA.so --link --compare` | Write the original as one ELF object per original object (`build/split/obj`, via `tools/elfwriter.py`) and `build/split/link.sh`, relink with ld.bfd, compare every section and the whole file (~1 min). `--diff LIB` only compares |
| `tools/dwarflayout.py lib/armeabi-v7a/libGTASA.so` | Each compile unit's slice of every debug section (used by `split.py`); cached in `build/.cache` |
| `tools/zipmember.py URL MEMBER OUT` / `URL --tree PREFIX OUTDIR` | Fetch one file (or a directory) from a remote zip with HTTP range reads |
| `tools/units.py lib/armeabi-v7a/libGTASA.so` | Regenerate `config/units.csv`: the original objects in link order, with sources and code ranges |
| `tools/dwarf2h.py lib/armeabi-v7a/libGTASA.so [--check] [--only Maths/]` | Generate headers from DWARF into `build/dwarf-headers` (~25 s; anonymous enums too, as `enum { ... };` under a comment naming their file and line); `--check` compiles each and checks layouts. `--check-src src` checks the hand-written headers instead. See `docs/headers.md` |
| `tools/defsites.py lib/armeabi-v7a/libGTASA.so Code/Maths/ [--all]` | Where each function was defined: inline in a header (and the line) or out of line in a `.cpp` |
| `tools/vtables.py lib/armeabi-v7a/libGTASA.so HEADER... [-v]` | Check the hand-written headers' vtables against the original's, slot by slot; on `lib/arm64-v8a/libGTASA.so` too (8-byte slots from its RELA relocations, the probes compiled for arm64) |
| `tools/virtcheck.py lib/armeabi-v7a/libGTASA.so HEADER... [-v]` | Compare a header's in-class virtual bodies with the original's copies, and flag bodies for functions the original defines in a `.cpp`; on `lib/arm64-v8a/libGTASA.so` too (the probe compiled for arm64) |
| `tools/permuter.py lib/armeabi-v7a/libGTASA.so FILE.cpp MANGLED [-n 400] [-I DIR] [--cases] [--exhaustive] [-j N]` | Search the order of the statements between `// PERMUTE BEGIN`/`END` for one that matches (operand order follows load/call positions; see `docs/headers.md`). `--cases` permutes a switch's case groups (literal pool and compare order); `--exhaustive` tries every order (up to 8 units), `-j` at a time |
| `tools/emptycases.py lib/armeabi-v7a/libGTASA.so FILE.cpp MANGLED PIECE.o FIRST LAST VALUES [-k 2] [--wrapper UNIT.cpp] [--cflags "..."]` | Try empty `case V: break;` labels before a switch's cases (lines FIRST..LAST, cases in line-table order): SimplifyCFG drops each and moves the last case into its slot, so they reorder the case list (literal pool, hoisting) without moving code. Checks bytes and relocation order |
| `tools/locals.py lib/armeabi-v7a/libGTASA.so MANGLED... [--dwarf-order]` | An original function's parameters, locals (types, declaration lines, blocks, `DW_AT_const_value`s) and inlined calls (call line, code ranges) from the DWARF, following abstract origins (locals that only the abstract DIE lists are marked `[abstract only]`). Locals are sorted by declaration line, with `#N` their position in the DWARF's listing (not the declaration order). Inlined calls that left no instructions aren't listed. Takes `lib/arm64-v8a/libGTASA.so` too |
| `tools/anno.py lib/armeabi-v7a/libGTASA.so MANGLED... [--obj our.o] [-l]` | A function's disassembly with what each instruction refers to: GOT slots, call targets through the PLT, strings, `vldr`/`adr` constants, literal pools as `.word`; `-l` adds source lines; `--obj` shows ours with its relocations; `--words`/`--ptrs ADDR N` dump data. On `lib/arm64-v8a/libGTASA.so` (and arm64 objects) it decodes A64: `adrp` + `add`/`ldr`/`str` followed to GOT slots, symbols, strings and float constants, calls through the AArch64 PLT, erratum 843419 veneers undone; `--ptrs` reads 8-byte pointers from their RELA relocations |
| `tools/idiff.py lib/armeabi-v7a/libGTASA.so our.o MANGLED... [-C 2] [--all] [-n] [-m [-l]] [-b]` | Align our function with the original's instruction by instruction (ignoring PC-relative offsets) and show only where they differ, with a similarity ratio: for large functions, where funcdiff's first differing byte says little. `-m`: align by mnemonic only (registers and operands ignored, `movs`/`mov.w` folded, calls by callee), with each side's source lines and a table of the instructions only one side has per original line: missing or extra code against register allocation (a function bytes short with `0 only in the original, 0 only in ours` is registers only); `-l` only the table. `-b`: list the aligned branches (and `tbb`/`tbh` cases) whose targets don't correspond through the alignment, with the branch's and both targets' source lines: a statement in the wrong `if` when every instruction aligns (`docs/decompiling.md` §4.11). Takes `lib/arm64-v8a/libGTASA.so` and an arm64 object too (the linker's `adrp`/`:lo12:` immediates ignored, `b.cc`/`cbz`/`tbz` and each jump table case checked by `-b`) |
| `tools/switchcases.py lib/armeabi-v7a/libGTASA.so MANGLED [--list] [--nth 0] [-l]` | Split a `tbb`/`tbh` switch (arm64: an offset table) of the original into its cases, each with the blocks it reaches (shared tails printed once): to draft big command handlers |
| `tools/casediff.py lib/armeabi-v7a/libGTASA.so our.o MANGLED [--cases 1602-1650] [-v CASE] [-a]` | Compare a big `switch` of ours with the original's case by case (both jump tables split as `switchcases.py` does): which cases differ and by how much; `-v CASE` aligns one case |
| `tools/claims.py [--stale-days 7] [--stale \| --available]` | The claimed chunk and nonmatching issues with their claimant and last activity (comments, pull requests titled `#N: ...`), stale claims flagged (`docs/workflow.md#claims`); `--available`: the open chunks nobody holds, parked ones first. Read-only |
| `tools/release.py N [--note "..."] [--post]` | Park (release) chunk N: a "Released." comment saying where each unit stands (`src/`, a `wip/` draft with its first comment and matching count, not started); for a nonmatching issue, the object's rows left. Run it whenever you stop a chunk with work left, after its PR merges |
| `tools/nonmatching.py [--create] [-n]` | One `nonmatching` issue per object with functions in `config/nonmatching.csv` (`Nonmatching: <source>`, its functions and notes): lists objects without one and open issues with no rows left; `--create` opens the missing ones (`docs/workflow.md#claims`) |
| `tools/foldsymptoms.py [--dry-run]` | Fold the symptom files staged in `docs/symptoms/` into `docs/decompiling.md` §4: each becomes a row at the end of the table its `Family: 4.x` line names, is listed in the folder's README and deleted; refuses (changing nothing) files with no or an unknown family. A maintainer runs it now and then, as one PR |
| `tools/lines.py lib/armeabi-v7a/libGTASA.so MANGLED... [--obj our.o] [-c] [--cols]` | An original function's instructions grouped by source line (every row of the DWARF line table; `file:0` runs are line-0 rows, code the compiler made up or merged): the source's statement order and layout; `--obj` shows ours the same way (arm64 objects too); `--cols` groups by line and column (operand order, nesting depth: `docs/decompiling.md` §4.11) |
| `tools/storeruns.py lib/armeabi-v7a/libGTASA.so MANGLED... [--obj our.o] [--min 2]` | A function's runs of stores to one object in code order, with lines and columns, flagged where several share a location (a memset, a merge), and the source order LLVM 5's unchaining rule gives back (the first two of each run swapped, again every 19 stores); a run that disagrees with the line table has something else going on (`docs/symptoms/store-order-from-unchained-stores.md`) |
| `tools/m2rorder.py SRC.cpp MANGLED [-I DIR] [--search A,B] [--split N:K] [-v]` | Why a loop's phis (or two locals' registers) come out in another order: simulates mem2reg's processing order from SROA's input, prints the real phi order, and with `--search` the alloca changes that give a wanted order (`docs/symptoms/mem2reg-phi-order.md`) |
| `tools/irfunc.py IN.ll MANGLED OUT.ll` | Cut an IR module down to one function's definition (the others become declarations) for fast IR experiments: working from the IR when a function is stuck on register allocation and the like (`docs/decompiling.md` §5: round trip with `-emit-llvm-uselists` and `tools/cc.sh --ir`, find the IR edit that gives the original's bytes, then the source) |
| `tools/inline_users.py lib/armeabi-v7a/libGTASA.so FILTER [--code]` | The smallest functions that inlined each inline function (to reproduce and check its body); `--code` disassembles the smallest |
| `tools/inline_code.py lib/armeabi-v7a/libGTASA.so MANGLED... [-n 3]` | The code an inline function left in its users (from the DWARF's inlined-subroutine ranges), smallest copies first |
| `tools/refheader.py Code/X/Y.h` | Copy a reference header (and what it includes) into `src/` to start a hand-written one |
| `tools/dwcmp.py lib/armeabi-v7a/libGTASA.so our.o [-f MANGLED] [-a] [-v] [--no-calls] [--frame] [--loclists] [--inlined] [--types] [--scopes]` | Compare our object's DWARF with the original's per function: missing, extra and reordered locals, inlined callees' locals we lack, function-scope statics, and the inlined calls (`calls-missing/extra/moved`: an extra `CMaths::Min`/`Max`/`Abs` is a `MIN`/`MAX`/`ABS` macro in the original, a missing helper one the draft spells out). `--frame`: stack locals at other offsets, and a frame larger or smaller. `--loclists`: each local's location list as a shape (`=0 =1` constants, `r4`, `sp+0x14`, `const=1`, `-`) against the original's: a flag set by `if (...) x = true;`, an initialiser at the declaration, a value kept or recomputed. `--inlined`: the same for every inlined call's parameters and locals, against the original's copy of that call (`inl!  FindLeastFavoriteRadioStation@1290: i`): a folded-away argument's `const=N`, arguments the other way round, where an inlined loop starts. `--types`: each paired local's and parameter's type (the function's own and its inlined calls'), typedefs by name: `type!  MatFXGetData@3329: pass: original RwUInt8 / ours RwUInt32` (`types:`, another width, sign or struct) or `(typedef only)` (`typedefs:`, `int` against `Int32`: same code, the original's spelling). `--scopes`: the lexical block each local is declared in against the original's (blocks paired by shared locals and code ranges): `scope!` a local in another block, with both block paths (depth, each block's first line and range), `nest!` locals a block encloses on one side and its pair doesn't (a scope opened too early or too late, a block nested in its sibling), `block missing/extra`; for a frame or reload difference around address-taken locals. The quickest check on a near-miss (`docs/decompiling.md` §4.11) |
| `tools/cuenums.py lib/armeabi-v7a/libGTASA.so build/cc/<obj> [...] [--all] [--brief] [--no-locals \| --all-locals]` | A unit's enum types (named, or anonymous by first enumerator), file- and class-scope constants and function-scope `const` locals with a `DW_AT_const_value` (tweak floats), in our object's DWARF against the original's compile unit for the same source: `only in the original` (a value the original spelled by name that ours writes as a number, with every enumerator's value to map it), `only in ours` (a name the original didn't write there: a `#define` or the number), `differ` (other enumerators or values; the same enum in another scope, `CPickup::` against the file scope). Case labels put no enum in the DWARF, only expressions and declared entities do. ~0.5 s per object; arm64 too (`lib/arm64-v8a/libGTASA.so build/arm64/cc/<obj>`; name from armv7's: arm64's lists also show what that build emitted differently). `docs/workflow.md#naming` |
| `tools/model-ids.py [--obb PATH] [--patch PATH] [--game DIR] [--check]` | Write `src/Code/Core/ModelIds.h` (committed; a `#define MODEL_<NAME> <id>` for every model, sorted by ID) from the game's IDE files, read from the two OBBs under `data/oob/com.rockstargames.gtasa/` as the game finds them (main first, then patch; extracting nothing) or from an extracted tree (`--game`); `--check` writes nothing and fails if the committed header is out of date. The build never needs it (`docs/workflow.md#naming`) |
| `tools/gotrefs.py lib/armeabi-v7a/libGTASA.so MANGLED` | The globals a function of the original loads, in order (on `lib/arm64-v8a/libGTASA.so`, from its `adrp` + `ldr`/`add` pairs) |
| `experiments/wine-clang/wcc.sh` (`tools/cc.sh`'s arguments), `measure.py`, `bisect.sh` | The original's host compiler, the Windows NDK r15c `clang.exe`, under wine: compile with it, compare every unit with `ndk-clang`, find the pass where they part. Only 2 `wip/` drafts differ (use-list order; `docs/toolchain.md#the-windows-host`); setup in its README |
| `tools/build-debug-clang.sh [LLVM_CLONE CLANG_CLONE]` | Download (or export from clones) the original compiler's exact sources (Android's LLVM/clang forks pinned by NDK r15c), verify them by git tree hash, and build an assertions-enabled clang (and LLVM's `opt` and `llc`, for arm64 IR; rerun it to add them to an older build) into `build/clang-r15c-build` (~5 min); its code equals `clang.exe`'s (`docs/toolchain.md#a-debug-build-of-the-compiler`). The sources stay in `build/clang-r15c-src`: read LLVM there, not the 5.0 release |
| `tools/cc-debug.sh [--arch armv7\|arm64] [--lib] [--c\|--c++\|--ir] src out.o [-mllvm -debug-only=regalloc ...]` | Compile with that build and `tools/cc.sh`'s flags: LLVM's `-debug-only` traces (regalloc, isel, jump-threading, machine-sink, branchfolding...) for why a register or block came out as it did. No wine, so it runs in the sandbox |
| `llvm-dwarfdump --name=CPed --show-children lib/armeabi-v7a/libGTASA.so` | Dump a type with member offsets |

## Gotchas

- **pyelftools over the full DWARF (63 MB file) is slow**, minutes per pass. `funcdiff.py` caches the original's
  function table in `build/.cache`, so only its first run is slow. For whole-DWARF work, stream
  `llvm-dwarfdump --debug-info` instead (5 s; `tools/dwarf2h.py` has a parser). Delete `build/.cache/dwarf2h-*`
  after changing `dwarf2h.py`'s extractor.
- **`funcdiff.py` counts functions missing from the original as non-matching** (`?` lines). That usually means the
  name differs, e.g. a parameter type that mangles differently (`long` vs `int`).
- **`-g` changes code generation** in this clang. Always compile with it.
- **The game is C++14** (C++11 or later from libc++'s `std::nullptr_t`; 14 from `new T[int]`, which has no
  negative-count check in the original), but this clang defaults to `gnu++98`; `tools/cc.sh` passes `-std=gnu++14`.
- **Check struct layouts before blaming flags.** Compare member offsets from DWARF in the original against an object
  compiled with `-g`; that's how libjpeg's 1-byte `boolean` was found.
- **Source shape matters**, not just logic: `LimitRadianAngle` only matched with the clamp written as
  `Min(Max(...))`.
- **Decompile from the binary, not from re3 or gta-reversed** (user decision): nothing checks those against the
  original, so they aren't a source for logic or constants either.
- libjpeg's files were compiled **as C++** (uppercase `.C`), so their symbols are mangled. zlib, libpng, OpenAL Soft
  and mpg123 are C.
- **The NDK's default `ld` is gold**; the original was linked with `ld.bfd`. Call it explicitly.
- **The original's `.dynstr` order is an oracle** for which object first mentions each symbol (ld adds names as it
  reads objects in link order, and clang sorts each object's names). Use it to check object ownership.
- **A unit's DWARF says which names its source used.** Clang 5 puts an enum (or a named constant, or a tweak
  float) into a compile unit's DWARF only when an expression or declaration there uses it; `case` labels don't. So
  an enum in the original's CU and not in ours is a value we still write as a number, and one in ours and not in the
  original's is a name the original didn't use: make it a `#define` with the same name, or go back to the number,
  since an enum adds DWARF the original lacks (`dwcmp --types` doesn't see this; compare the CU's enum lists, e.g.
  with `tools/cuenums.py` once #2220 is on main). Invented names count too: several of ours turned out to be the
  DWARF's under other names, or the same values in a class the original nests them in.
- **Claude Code's sandbox and the shared `.git/config`:** a git command that writes `.git/config` (`branch -D`,
  `config`, a push with `-u`) run inside the sandbox can leave an empty, read-only `.git/config.lock` behind, which
  then blocks every worktree's config writes. Run those with the sandbox disabled; an empty lock older than a minute
  with no git process running is stale and can be removed.
- **What's inline in a header changes the code**: `CVector()` must be an empty inline constructor, or callers call
  it. Check a unit with `tools/funcdiff.py lib/armeabi-v7a/libGTASA.so build/cc/<object>` when the build differs.
  An explicit `inline` on an in-class definition also matters (it raises clang's inline threshold).
- **An inline's body is in its users' code**: `tools/inline_code.py` shows it from the DWARF's inlined-subroutine
  ranges; an in-class virtual also has an out-of-line copy (define the class's key function in a probe to emit
  the vtable and compare them all with `funcdiff.py`).
- **The original was linked on Windows**, against the Windows NDK r15c's `libgcc.a` (same code as Linux's, other
  debug info).
- **ld's `$d` symbols in `.symtab`'s last (unnamed) group mark every game input section** in the data sections and
  unwind tables, in link order: the best ownership oracle there. `split.py` relies on them.
- After changing `elfmodel.py` or `config/units.csv`, delete `build/.cache/elfmodel-*`.
- **Third-party files are committed under `thirdparty/`** (user decision, 2026-10-31): zlib, libjpeg, libpng, mpg123, OpenAL Soft and NVIDIA's
  helpers with our changes applied (diffs in `thirdparty/patches/`), the Windows NDK's `clang.exe` and `libgcc.a`.
  Nothing the build needs is downloaded but the game. Change a vendored file only together with its patch and
  `VENDOR.md` (`tools/vendor-thirdparty.sh` re-creates and checks them; `docs/third-party.md#vendored-copies`).
- **Downloads are untrusted data** (`tools/vendor-thirdparty.sh`'s, anything fetched to investigate): keep them
  under `build/` or a scratch directory, and don't run build scripts that come with them. One exception (user
  decision, 2026-10-31): `tools/build-debug-clang.sh` builds the original compiler's pinned LLVM/clang commits with
  their own CMake scripts, after checking each tree against its git tree hash.

## Decisions to respect

- **Match armv7 first** (32-bit, like the PC executable), not arm64.
- **Mirrored source tree under `src/`, full split and relink, Makefile** (`docs/source-layout.md`).
- **The goal is the whole `.so` 1:1**, with the original's DWARF and symbol table carried over (also for decompiled
  units). Pieces are written as ELF objects directly.
- **Work is tracked as GitHub issues, one per chunk** (`docs/workflow.md`): claim it with a comment, deliver a PR.
  Chunks are size-capped (~20 KB of code), with header chunks first (user decision). Ask the user before creating
  issues, except FAKEMATCH `cleanup` issues and the `Nonmatching:` issues `tools/nonmatching.py --create` opens
  (user decision, 2026-11-02).
- **Generated headers are a reference** for hand-written ones, not the source.
- **Third-party code with available source isn't decompiled or counted** in progress; it's built from upstream
  (committed under `thirdparty/` with our changes applied, as are the Windows NDK binaries: user decision,
  2026-10-31) and verified. Third-party code with no source is counted: RenderWare as its own area, the NVIDIA NvEvent code,
  modified NVIDIA file helpers and OpenAL's `alConfigMob.c` under Platform. Details in `docs/third-party.md`.
- **Progress is tracked on decompilati.onl** (the user's own site). The normal path is its GitHub App importing the
  CI's `armv7_report` artifact; while GitHub Actions can't run, `tools/post-reports.sh` posts the reports through the
  API with the key in `~/.config/gtadecomp-key` (user decision, 2026-10-26). See `docs/progress-tracking.md`.

## Keeping the docs current

Pull requests run in parallel, so the docs are laid out to keep them from editing the same lines:

- After each work session, add a new file to `docs/journal/` (`YYYY-MM-DD-HHMM-<slug>.md`, see its README): done,
  learned, decided, next. Never edit other entries except to mark a claim as corrected.
- A new symptom for `docs/decompiling.md`'s table goes in its own file in `docs/symptoms/` (see its README), not
  in the table, with a `Family: 4.x` line naming its family (§4's section); `tools/foldsymptoms.py` folds them in.
- Don't keep counts or lists of done units in the docs: `src/`, `wip/`, `make report` and the badges say it.
- Update `docs/roadmap.md` when a milestone changes, and the reference doc a finding belongs to (the journal is
  history; the reference docs are the current truth).
- Mark anything unverified as **unconfirmed** and say how to verify it.
- When something earlier turns out wrong, fix the reference docs and mark the old journal claim as corrected rather
  than deleting it.
- Update this file when the state, tools or environment change.
