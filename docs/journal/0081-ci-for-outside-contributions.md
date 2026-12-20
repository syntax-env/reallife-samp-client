# 2026-10-21: CI for outside contributions

**Done**

- Pull requests no longer run `build.yml` (now `main` only). `pr.yml` is an empty trigger; `verify.yml`
  (`workflow_run`, the default branch's copy) checks out `main`, takes the pull request's `src/` and
  `config/nonmatching.csv` as data (`tools/ci-pr-files.sh`), compiles them before the original or the secrets are on
  the runner, then fetches the original, links, compares and posts the `verify / match` commit status
  (`docs/workflow.md#ci`). The first version (#286) used two workflows and an artifact between two runners; at the
  user's suggestion it's now this single job.
- `tools/configure.py` writes separate compile and graft rules (`make compile` needs no original) and checks
  `config/nonmatching.csv`'s rows, which reach recipes. `tools/ci-summary.py` is the job summary both workflows share.
- CI's NDK is trimmed to the parts the build uses (577 MB instead of 3 GB; it was about 5 of a run's 9 minutes, plus 2
  minutes freeing disk for it) and `NIX_BUILD_SHELL=bash` skips a nixpkgs channel download. A `build.yml` run went
  from about 9 minutes to about 3. A Nix store cache (`nix-community/cache-nix-action`) didn't help (the NDK was
  rebuilt despite the hit) and was dropped.
- `.github/CODEOWNERS`: the user owns everything but `src/`, `wip/`, `docs/` and `config/nonmatching.csv`.

**Decided**

- The user wants the repository public later, open to contributions from other agents. Pull request code must never
  run where the APK secrets or the original are.
- The trigger stays `workflow_run`, not `pull_request_target`: the same exposure as written, but harder to break by
  accident in a later edit.

**Next**

- (user, on GitHub) branch protection for `main`: `verify / match` required, "Require review from Code Owners". The
  single-job `verify.yml` is **unconfirmed** until the first pull request after it's merged (the two-job version
  passed on #287).
