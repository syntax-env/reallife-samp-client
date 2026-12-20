# 2026-10-31: third-party sources and the Windows NDK binaries are committed

## Done

- **User decision:** every third-party dependency is vendored, the library sources with our changes applied and
  the toolchain binaries, and the download step is gone. This reverses the earlier rule that nothing downloaded is
  committed (downloads were kept under `build/`).
- `thirdparty/` now holds, in the layout `build/thirdparty` had (so tools from before the change work when pointed
  at it):
  - `zlib-1.1.3/`: the 14 sources the original has, their headers, `README`; unmodified;
  - `jpeg-6b/`: the 37 library sources, their headers, `README`, our `jconfig.h`, `jmorecfg.h` with the game's
    configuration applied;
  - `nvidia-tegra/`: the 17 samples pack files, with `oswrapper.patch` applied;
  - `ndk-r15c-windows/`: `llvm/bin/clang.exe`, `libwinpthread-1.dll`, `llvm/lib64/clang/5.0.300080/include/` and
    `libgcc.a` (~67 MB; `clang.exe` is 56 MB, under GitHub's 100 MB limit; plain git, no LFS), marked binary in
    `.gitattributes` (and `thirdparty/** -text`, so nothing is converted);
  - `patches/`: the two diffs against upstream, moved from `thirdparty/jpeg-6b/` and `thirdparty/nvidia-tegra/`,
    kept as the record of our changes;
  - a `VENDOR.md` per directory: upstream URL, sha256s, what was taken and left out, our changes, licence.
- Every file was checked before committing: the tarballs and the 17 NVIDIA files against the sha256s
  `tools/fetch-thirdparty.sh` pinned (and downloaded again from upstream by the new script: identical), the NDK files
  against `llvm.sha256` and libgcc's sha256.
- `tools/cc.sh`, `tools/split.py`, `tools/configure.py` and `tools/verify-thirdparty.sh` read `thirdparty/`;
  `tools/fetch-thirdparty.sh` is deleted. Its successor, `tools/vendor-thirdparty.sh`, is maintenance only: it
  re-creates `thirdparty/` from upstream into `build/vendor` and diffs it (`--ndk` re-downloads the NDK binaries,
  `--update` writes over `thirdparty/`). Kept because it is the executable record of where each file came from, and
  the way to move a library to another version.
- CI (`build.yml`, `verify.yml`) no longer fetches or caches third-party files: the checkout has them. `verify.yml`
  still takes only `src/`, `wip/` and `config/nonmatching.csv` from a pull request, so the compiler and libraries
  are `main`'s.
- `tools/verify-pr.sh` compiles with `main`'s committed `thirdparty/` (read-only in the sandbox, as part of the
  tree). While `main` predates this change it binds the verifying checkout's `thirdparty/` as `build/thirdparty`
  (same layout); `tools/post-reports.sh`'s worktree links it the same way for older commits.
- Docs: `docs/third-party.md#vendored-copies` (layout, provenance, licences, updating), `toolchain.md`,
  `source-layout.md`, `workflow.md`, `contributing-with-agents.md`, `README.md`, `CLAUDE.md`.

## Learned

- Repository size: the vendored files are 70.6 MB in the tree and about 22.5 MB packed (the repository's pack was
  about 6 MB before). Every checkout and CI run carries them.
- Licences: zlib's and the IJG's allow redistribution with their notices (kept). The NDK binaries come under the
  NDK's licences (LLVM's NCSA licence, GPL with the GCC Runtime Library Exception for `libgcc.a`, winpthreads'
  MIT-style licence). **The NVIDIA helpers' licence is unconfirmed**: their headers only say "All rights reserved"
  with a disclaimer, and they come from a third party's GitHub copy of the samples pack, without its EULA. Check it
  before the repository is made public.

## Verified

From a worktree with no `build/thirdparty` at all:

- `make report`: `build/libGTASA.so: identical to the original`.
- `tools/verify-thirdparty.sh`: zlib 75/75, libjpeg 186/189 (as before).
- `nix-shell nix/ci-shell.nix --run 'make report'` from an empty `build/`: identical; `build/wip-matching.csv`
  equal to `main`'s (6,864 matching draft functions).
- `tools/verify-pr.sh --ref HEAD`: compile, match, format, regressions all ok. Against today's `main` that goes
  through the fallback (`main`'s tools with this checkout's `thirdparty/` as `build/thirdparty`); a copy with `main`
  set to this branch (no `build/thirdparty`, the sandbox's compiler from the tree's `thirdparty/`) also gave all four
  ok.
- `tools/vendor-thirdparty.sh`: zlib, libjpeg and the NVIDIA files downloaded again from upstream, patched and
  diffed: identical to the committed copies; the NDK binaries' sha256s check.

## Next

- Everyone: pull; `build/thirdparty` can be deleted. Nothing to fetch any more but the game.
- Once this is on `main`, `tools/verify-pr.sh`'s and `tools/post-reports.sh`'s fallbacks for older commits are only
  needed for commits from before it.
