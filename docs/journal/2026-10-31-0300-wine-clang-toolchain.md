# 2026-10-31: the build compiles with the Windows NDK's clang.exe under wine

**Done:**
- **Decision (the user's, relayed by the coordinating session):** the build's compiler is the Windows NDK r15c
  `clang.exe` under wine, the original's own compiler build, rather than the MSVC-CRT-style `qsort` preload into
  `ndk-clang` (`experiments/host-qsort/`, kept as an experiment). The preload only covers `qsort`, not the
  `std::sort` inlined into each clang binary (TaskCarAccessories' case), and it reimplements the CRT's sort from
  memory.
- `tools/fetch-thirdparty.sh` fetches `clang.exe`, `libwinpthread-1.dll` and the builtin headers
  (`lib64/clang/5.0.300080/include`) from the official Windows NDK zip with HTTP range reads
  (`tools/zipmember.py --tree`, new: a directory's members in one read; ~60 MB, 7 s), sha256s in
  `thirdparty/ndk-r15c-windows/llvm.sha256`, into `build/thirdparty/ndk-r15c-windows/llvm/` in the NDK's layout, so
  `clang.exe` finds its resource directory itself.
- `tools/cc.sh` runs it with `wine` (`wine64Packages.minimal`, wine 11.0, added with `util-linux` for `flock` to
  `devenv.nix` and `nix/ci-shell.nix`): the prefix is `build/wine`, made once by the first compile under a lock;
  the object and `-MF` file go to a short temporary directory (the 260-character `MAX_PATH`). `GTASA_CLANG=linux`
  keeps the Linux `ndk-clang`. `experiments/wine-clang/measure.py` and `bisect.sh` use that for their Linux side.
- The CI cache keys include `llvm.sha256`; CI's `tools/fetch-thirdparty.sh` steps already fetch everything.
- `Automobile.cpp` matches 133/133 with `clang.exe`, and `make` is identical with it in `src/` (checked on the
  follow-up branch `automobile-from-source`). It stays in `wip/` here: CI compiles pull requests with `main`'s tools,
  so the move goes in its own pull request once this one is on `main` (closing #184). `TaskCarAccessories.cpp`'s `CTaskComplexGoToCarDoorAndStandStill::
  CreateFirstSubTask` is now 660 bytes, the original's size (two literal-pool entries swapped); the draft's comment
  says so. Its other function is still 2 bytes short, so the unit stays in `wip/`.

**Verified (2026-10-31, 32 threads):**
- `make` (devenv shell): identical, from a clean `build/` (no `build/wine` either), also with `Automobile.cpp` in
  `src/`. The CI shell
  (`nix-shell nix/ci-shell.nix --run 'tools/fetch-thirdparty.sh && make report'`, same wine store path): identical.
- `build/wip-matching.csv` against the `ndk-clang` build of the same tree: the only change is Automobile's three
  functions; no draft lost or gained anything else.
- `tools/verify-thirdparty.sh` with `clang.exe`: zlib 75/75, libjpeg 186/189 (unchanged).
- verify-pr's bubblewrap sandbox, unchanged flags, around `make compile` with this branch's tools: works, and all
  628 objects are byte-identical to the ones compiled outside it. The "Bad system call" seen earlier is Claude
  Code's own Bash sandbox, whose seccomp filter forbids Unix sockets (`wineserver: socket: Operation not
  permitted`); bubblewrap adds no seccomp filter.
- Cost: a full `make compile` takes 33 s instead of 7 s; `Automobile.cpp` 1.5 s instead of 0.9 s; a small unit
  0.2–0.4 s instead of 0.04 s (wine's start-up). No wine compile failed in three full builds (~1900 compiles;
  `measure.py` had seen occasional failures with the host's wine 11.20 Staging and retried them).

**Learned:**
- The Windows NDK's builtin headers are identical to the Linux NDK's (`diff -r`).
- Objects from `clang.exe` don't depend on the prefix, `/tmp` or the sandbox: the same bytes inside and outside
  bubblewrap.

**Next:**
- Everyone: re-enter the shell (direnv rebuilds it with wine) and run `tools/fetch-thirdparty.sh` once. Agents
  must run builds outside Claude Code's sandbox (they already needed to for the Nix daemon here).
- `tools/verify-pr.sh` and CI's `verify.yml` compile with `main`'s tools, so they use `clang.exe` only once this
  is on `main`; then `automobile-from-source` (Automobile.cpp to `src/`, closes #184) can merge.
- TaskCarAccessories (#168): only the literal-pool order of `CreateFirstSubTask` and the 2-byte
  `CTaskComplexCarSlowBeDraggedOutAndStandUp::CreateFirstSubTask` are left.
