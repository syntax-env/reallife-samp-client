# 2026-11-30: going public, CI for forks and the GPLv3 licence

**Done**
- Added `LICENSE`: the GNU GPL v3.0 text, byte for byte gnu.org's `gpl-3.0.txt` (sha256 3972dc97...6986), and a
  Licence section in the README. Vendored code under `thirdparty/` keeps its own licences (`VENDOR.md`).
- `verify.yml`: both jobs (`match`, `format`) now run only when the pull request's head is a branch of this
  repository (`if: github.event.pull_request.head.repo.full_name == github.repository`). A fork's pull request
  never reaches the self-hosted runner or the APK secrets, which `pull_request_target` would otherwise hand it.
  `actionlint` is clean. `build.yml` only runs on pushes to `main` and uploads only the reports, so it's unchanged.
- `docs/workflow.md#ci`, `docs/contributing-with-agents.md` and `CLAUDE.md` describe the public repository: forks
  open pull requests, run `tools/verify-pr.sh` themselves, and the maintainer reruns it before merging.

**Decided (maintainer, 2026-11-30)**
- The repository goes public under the GPLv3. Links to `Almamu/gtasa-pc-matching` stay, as that repository is going
  public too.

**Next**
- Before switching visibility: `thirdparty/nvidia-tegra/VENDOR.md` still marks the NVIDIA helpers' licence
  unconfirmed, and the Windows NDK's `NOTICE` files aren't vendored (`thirdparty/ndk-r15c-windows/VENDOR.md`).

**Later the same day**
- The workflows run on GitHub's runners again (maintainer: "runners should be github's now"). Every job is
  `runs-on: ubuntu-24.04` with `cachix/install-nix-action@v30`, as before #1094 (2026-11-01), and `git` instead of
  the static Git the self-hosted worker needed. `tools/setup-nix-portable.sh` is no longer used by CI. The fork
  guard stays, because `pull_request_target` would hand a fork's pull request the APK secrets.
