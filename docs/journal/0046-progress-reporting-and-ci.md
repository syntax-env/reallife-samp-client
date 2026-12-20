# 2026-10-20: Progress reporting and CI

**Done**

- `tools/report.py` (`make report`) writes the decompilati.onl report: 867 of 15,682 functions, 126,682 of
  3,979,688 bytes matching (3.2%).
- `.github/workflows/build.yml`: on every push to `main` and every PR it downloads the APK and keeps its native
  libraries, then runs `make report`. On `main` it uploads the `armv7_report` artifact for decompilati.onl's GitHub
  App.
- `nix/ci-shell.nix` gives CI the build's tools without devenv's reverse-engineering ones. A clean worktree with
  only `lib/` built identical and wrote the report in about a minute.

**Learned**

- **Corrected:** the progress baseline (15,721 functions, 3,987,406 bytes) counted 39 NDK library functions
  (7,718 bytes) as Game: libandroid_support's musl stdio and multibyte code and libgcc's `_arm_cmpdf2`. The
  baseline is now 15,682 functions and 3,979,688 bytes. RenderWare (1,905) and Platform (459, split as OSWrapper
  50,002 / NVIDIA 19,786 / OpenAL 708 bytes) match the earlier figures exactly.
- The relink needs `libOpenAL32.so` and `libImmEmulatorJ.so` besides `libGTASA.so`, so CI needs the APK's whole
  `lib/armeabi-v7a`.
- Out-of-line copies of inline functions reach their file through `DW_AT_abstract_origin`, not
  `DW_AT_specification`.
- decompilati.onl's GitHub App only parses objdiff's report format from artifacts, and only imports into projects
  whose dashboard artifact setting names the artifact (or is `*`). The report is now objdiff's format by default.

**Decided**

- Reports go through the GitHub App and a workflow artifact, not the API key (user decision).
- CI gets the game's libraries from a password-protected copy of the APK. They live only for the run and aren't
  cached.

**Next**

- Done the same day: the APK is served from `gtasa.alma.mu` (nginx basic auth on alexis.loading.es, set up by the
  user with a script; the session's permission checks refused the SSH hop). The first CI run built identical.
- The user: register the project and install the GitHub App.
- Later: count `data`, and maybe report `wip/` units as non-matching.
